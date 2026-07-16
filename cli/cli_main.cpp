// ════════════════════════════════════════════════════════════════════════
//  gitsmart-cli — 命令行辅助接口
//
//  把核心 AI 功能（提交信息生成 / 语义 Diff / 自由问答 / 配置）暴露为
//  子命令，便于集成到脚本或 Git Hook。复用 GUI 使用的同一批核心模块
//  （ai_helper / semantic_diff / gitservice），不依赖 Qt Widgets。
//
//  退出码：0 成功；1 运行错误（AI 调用失败 / 无输出）；
//          2 用法错误；3 环境错误（非 Git 仓库 / 缺少配置）。
// ════════════════════════════════════════════════════════════════════════
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QTextStream>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "ai_helper.h"
#include "semantic_diff.h"
#include "gitservice.h"

#include <cstdio>

#ifdef Q_OS_WIN
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <io.h>
#endif

namespace {

// ── 跨编码安全的控制台输出 ──
// Windows cmd.exe 默认代码页为 GBK，直接写 UTF-8 字节会乱码。
// 因此：目标是真实控制台时，转 UTF-16 用 WriteConsoleW 写（绕开代码页，
// 中文稳定正确）；被重定向到文件/管道（脚本 / Git Hook 场景）时，写
// UTF-8 字节，保证下游拿到标准 UTF-8。
class OutStream {
public:
    explicit OutStream(FILE *stream) : m_file(stream) {}

    template <typename T>
    OutStream &operator<<(const T &value)
    {
        QTextStream ts(&m_buffer);
        ts << value;
        return *this;
    }

    void flush()
    {
        if (m_buffer.isEmpty())
            return;
#ifdef Q_OS_WIN
        const int fd = _fileno(m_file);
        const HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
        DWORD mode = 0;
        if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode)) {
            // 真实控制台：写宽字符，绕开代码页。
            const std::wstring w = m_buffer.toStdWString();
            DWORD written = 0;
            WriteConsoleW(h, w.c_str(), static_cast<DWORD>(w.size()),
                          &written, nullptr);
            m_buffer.clear();
            return;
        }
#endif
        // 非控制台（文件 / 管道）或非 Windows：写 UTF-8。
        const QByteArray utf8 = m_buffer.toUtf8();
        std::fwrite(utf8.constData(), 1, static_cast<size_t>(utf8.size()), m_file);
        std::fflush(m_file);
        m_buffer.clear();
    }

private:
    FILE *m_file;
    QString m_buffer;
};

OutStream &sout() { static OutStream s(stdout); return s; }
OutStream &serr() { static OutStream s(stderr); return s; }

// 退出码常量
enum ExitCode { kOk = 0, kRuntimeError = 1, kUsageError = 2, kEnvError = 3 };

// ── AI 配置：环境变量优先，其次读取 GUI 保存的 QSettings ──
struct AIConfig {
    QString url;
    QString key;
    QString model;
    int     timeoutMs = 30000;
};

QString envOr(const char *name, const QString &fallback)
{
    const QString v = qEnvironmentVariable(name);
    return v.isEmpty() ? fallback : v;
}

// 加载配置：GITSMART_AI_* 环境变量覆盖 GUI 保存的设置。
AIConfig loadConfig()
{
    AIConfig c;
    c.url   = envOr("GITSMART_AI_URL",   getAIApiUrl());
    c.key   = envOr("GITSMART_AI_KEY",   getAIApiKey());
    c.model = envOr("GITSMART_AI_MODEL", getAIModel());

    int timeoutSec = getAITimeout();
    const QString envTimeout = qEnvironmentVariable("GITSMART_AI_TIMEOUT");
    if (!envTimeout.isEmpty()) {
        bool ok = false;
        const int t = envTimeout.toInt(&ok);
        if (ok && t > 0)
            timeoutSec = t;
    }
    c.timeoutMs = (timeoutSec > 0 ? timeoutSec : 30) * 1000;
    return c;
}

// 校验配置齐全，否则打印引导信息并返回 false。
bool ensureConfigured(const AIConfig &c)
{
    if (c.url.isEmpty() || c.key.isEmpty()) {
        serr() << "错误：AI 未配置。\n"
               << "  请在 GUI「文件 → AI 设置」中保存，或设置环境变量：\n"
               << "    GITSMART_AI_URL   API 地址\n"
               << "    GITSMART_AI_KEY   API 密钥\n"
               << "    GITSMART_AI_MODEL 模型名（可选）\n";
        serr().flush();
        return false;
    }
    return true;
}

// 解析仓库路径：给定则用给定值，否则用当前目录；校验是否在 Git 仓库内。
bool resolveRepo(const QString &given, QString *repoOut)
{
    const QString path = given.isEmpty() ? QDir::currentPath() : given;
    if (!GitService::isInsideGitRepository(path)) {
        serr() << "错误：不是 Git 仓库：" << path << "\n";
        serr().flush();
        return false;
    }
    *repoOut = path;
    return true;
}

// ── commit-msg：根据暂存区（或工作区）改动生成提交信息 ──
// 适合作为 prepare-commit-msg Hook 调用。
int cmdCommitMsg(const QStringList &args)
{
    QCommandLineParser p;
    p.setApplicationDescription("根据改动生成 Conventional Commits 提交信息");
    p.addHelpOption();
    QCommandLineOption repoOpt({"C", "repo"}, "仓库路径（默认当前目录）", "path");
    QCommandLineOption outOpt({"o", "output"}, "写入文件（Hook 场景，如 $1）", "file");
    QCommandLineOption workingOpt("working", "使用工作区改动而非暂存区");
    p.addOption(repoOpt);
    p.addOption(outOpt);
    p.addOption(workingOpt);
    p.process(args);

    QString repo;
    if (!resolveRepo(p.value(repoOpt), &repo))
        return kEnvError;

    const AIConfig cfg = loadConfig();
    if (!ensureConfigured(cfg))
        return kEnvError;

    // 收集 diff：默认 --cached（暂存区），--working 则看工作区。
    QStringList diffArgs{QStringLiteral("diff"), QStringLiteral("-U5")};
    if (!p.isSet(workingOpt))
        diffArgs << QStringLiteral("--cached");
    const GitService::Result diff =
        GitService::runGitCommand(repo, diffArgs, 15000);
    if (diff.standardOutput.trimmed().isEmpty()) {
        serr() << "错误：没有可分析的改动（"
               << (p.isSet(workingOpt) ? "工作区" : "暂存区") << " 为空）。\n";
        serr().flush();
        return kRuntimeError;
    }

    const QString prompt = QStringLiteral(
        "你是一个 Git 提交信息生成助手。\n"
        "根据以下 diff，生成一条符合 Conventional Commits 规范的提交信息。\n"
        "格式: <type>(<scope>): <description>\n"
        "type 可选: feat, fix, docs, style, refactor, test, chore, perf\n"
        "用中文描述。只输出一行提交信息，不要解释、不要 markdown。\n\n"
        "Git Diff：\n%1").arg(diff.standardOutput);

    const QString msg = askAI(cfg.url, cfg.key, cfg.model, prompt, cfg.timeoutMs);
    if (msg.isEmpty()) {
        serr() << "错误：AI 调用失败，请检查网络与配置。\n";
        serr().flush();
        return kRuntimeError;
    }

    if (p.isSet(outOpt)) {
        QFile f(p.value(outOpt));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            serr() << "错误：无法写入文件：" << p.value(outOpt) << "\n";
            serr().flush();
            return kRuntimeError;
        }
        f.write(msg.toUtf8());
        f.write("\n");
        f.close();
    } else {
        sout() << msg << "\n";
        sout().flush();
    }
    return kOk;
}

// ── review：对单个文件的改动做 AI 语义 Diff 分析 ──
int cmdReview(const QStringList &args)
{
    QCommandLineParser p;
    p.setApplicationDescription("对文件改动做 AI 语义 Diff 分析");
    p.addHelpOption();
    QCommandLineOption repoOpt({"C", "repo"}, "仓库路径（默认当前目录）", "path");
    QCommandLineOption jsonOpt("json", "以 JSON 输出结构化结果");
    p.addOption(repoOpt);
    p.addOption(jsonOpt);
    p.addPositionalArgument("file", "要分析的文件（相对仓库路径）");
    p.process(args);

    const QStringList pos = p.positionalArguments();
    if (pos.isEmpty()) {
        serr() << "错误：请指定要分析的文件。\n";
        serr().flush();
        return kUsageError;
    }

    QString repo;
    if (!resolveRepo(p.value(repoOpt), &repo))
        return kEnvError;

    const AIConfig cfg = loadConfig();
    if (!ensureConfigured(cfg))
        return kEnvError;

    const QString file = pos.first();
    const QString diff = getFileDiff(repo, file);
    if (diff.trimmed().isEmpty()) {
        serr() << "错误：文件无改动或不存在：" << file << "\n";
        serr().flush();
        return kRuntimeError;
    }

    const QString prompt = SemanticDiff::buildPrompt(file, diff);
    const QString raw = askAI(cfg.url, cfg.key, cfg.model, prompt, cfg.timeoutMs);
    const SemanticDiffResult r = SemanticDiff::parseResponse(raw);
    if (!r.success) {
        serr() << "错误：AI 分析失败或返回无法解析。\n";
        serr().flush();
        return kRuntimeError;
    }

    if (p.isSet(jsonOpt)) {
        QJsonObject obj;
        obj["file"] = file;
        obj["summary"] = r.summary;
        obj["intentAnalysis"] = r.intentAnalysis;
        obj["impactAssessment"] = r.impactAssessment;
        obj["keyChanges"] = QJsonArray::fromStringList(r.keyChanges);
        obj["suggestions"] = QJsonArray::fromStringList(r.suggestions);
        sout() << QString::fromUtf8(
            QJsonDocument(obj).toJson(QJsonDocument::Indented)) << "\n";
    } else {
        sout() << "文件: " << file << "\n";
        sout() << "总结: " << r.summary << "\n\n";
        sout() << "意图分析:\n" << r.intentAnalysis << "\n\n";
        if (!r.keyChanges.isEmpty())
            sout() << "关键变更:\n  - " << r.keyChanges.join("\n  - ") << "\n\n";
        sout() << "影响评估:\n" << r.impactAssessment << "\n\n";
        if (!r.suggestions.isEmpty())
            sout() << "审查建议:\n  - " << r.suggestions.join("\n  - ") << "\n";
    }
    sout().flush();
    return kOk;
}

// ── ask：自由问答，把 prompt 直接发给 AI ──
// prompt 可来自参数，或从 stdin 读取（便于管道：cat x | gitsmart-cli ask）。
int cmdAsk(const QStringList &args)
{
    QCommandLineParser p;
    p.setApplicationDescription("向 AI 发送任意提示词");
    p.addHelpOption();
    p.addPositionalArgument("prompt", "提示词；省略则从标准输入读取");
    p.process(args);

    QString prompt = p.positionalArguments().join(QLatin1Char(' ')).trimmed();
    if (prompt.isEmpty()) {
        QTextStream in(stdin);
        prompt = in.readAll().trimmed();
    }
    if (prompt.isEmpty()) {
        serr() << "错误：未提供提示词（参数或标准输入）。\n";
        serr().flush();
        return kUsageError;
    }

    const AIConfig cfg = loadConfig();
    if (!ensureConfigured(cfg))
        return kEnvError;

    const QString answer = askAI(cfg.url, cfg.key, cfg.model, prompt, cfg.timeoutMs);
    if (answer.isEmpty()) {
        serr() << "错误：AI 调用失败，请检查网络与配置。\n";
        serr().flush();
        return kRuntimeError;
    }
    sout() << answer << "\n";
    sout().flush();
    return kOk;
}

// ── config：查看当前生效配置，或写入 QSettings ──
int cmdConfig(const QStringList &args)
{
    QCommandLineParser p;
    p.setApplicationDescription("查看或修改 AI 配置");
    p.addHelpOption();
    QCommandLineOption setUrl("set-url", "设置 API 地址", "url");
    QCommandLineOption setKey("set-key", "设置 API 密钥", "key");
    QCommandLineOption setModel("set-model", "设置模型名", "model");
    QCommandLineOption setTimeout("set-timeout", "设置超时秒数", "sec");
    p.addOption(setUrl);
    p.addOption(setKey);
    p.addOption(setModel);
    p.addOption(setTimeout);
    p.process(args);

    const bool writing = p.isSet(setUrl) || p.isSet(setKey)
                      || p.isSet(setModel) || p.isSet(setTimeout);
    if (writing) {
        const QString url   = p.isSet(setUrl)   ? p.value(setUrl)   : getAIApiUrl();
        const QString key   = p.isSet(setKey)   ? p.value(setKey)   : getAIApiKey();
        const QString model = p.isSet(setModel) ? p.value(setModel) : getAIModel();
        int timeout = getAITimeout();
        if (p.isSet(setTimeout)) {
            bool ok = false;
            const int t = p.value(setTimeout).toInt(&ok);
            if (!ok || t <= 0) {
                serr() << "错误：超时必须是正整数（秒）。\n";
                serr().flush();
                return kUsageError;
            }
            timeout = t;
        }
        saveAIConfig(url, key, model, timeout);
        sout() << "配置已保存。\n";
    }

    // 打印当前生效配置（含环境变量覆盖），密钥脱敏。
    const AIConfig cfg = loadConfig();
    auto mask = [](const QString &s) {
        if (s.isEmpty()) return QStringLiteral("(未设置)");
        if (s.size() <= 6) return QStringLiteral("******");
        return s.left(3) + QStringLiteral("****") + s.right(3);
    };
    sout() << "当前生效配置（环境变量优先）：\n";
    sout() << "  URL    : " << (cfg.url.isEmpty() ? "(未设置)" : cfg.url) << "\n";
    sout() << "  Key    : " << mask(cfg.key) << "\n";
    sout() << "  Model  : " << (cfg.model.isEmpty() ? "(未设置)" : cfg.model) << "\n";
    sout() << "  Timeout: " << cfg.timeoutMs / 1000 << " s\n";
    sout().flush();
    return kOk;
}

void printUsage()
{
    sout()
        << "gitsmart-cli — Git 智能客户端命令行辅助接口\n\n"
        << "用法: gitsmart-cli <命令> [选项]\n\n"
        << "命令:\n"
        << "  commit-msg   根据暂存区改动生成提交信息（可用作 prepare-commit-msg Hook）\n"
        << "  review       对文件改动做 AI 语义 Diff 分析\n"
        << "  ask          向 AI 发送任意提示词（参数或标准输入）\n"
        << "  config       查看或修改 AI 配置\n\n"
        << "全局:\n"
        << "  -h, --help       显示帮助\n"
        << "  -v, --version    显示版本\n\n"
        << "配置（环境变量优先于已保存设置）:\n"
        << "  GITSMART_AI_URL / GITSMART_AI_KEY / GITSMART_AI_MODEL / GITSMART_AI_TIMEOUT\n\n"
        << "示例:\n"
        << "  gitsmart-cli commit-msg -C /path/to/repo\n"
        << "  gitsmart-cli review src/main.cpp --json\n"
        << "  echo '解释这段 diff' | gitsmart-cli ask\n"
        << "  gitsmart-cli config --set-model gpt-4o\n\n"
        << "Git Hook 示例 (.git/hooks/prepare-commit-msg):\n"
        << "  #!/bin/sh\n"
        << "  [ -z \"$2\" ] && gitsmart-cli commit-msg -o \"$1\"\n";
    sout().flush();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("gitsmart-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1"));

    QStringList args = app.arguments();
    if (args.size() < 2) {
        printUsage();
        return kUsageError;
    }

    const QString cmd = args.at(1);
    if (cmd == QLatin1String("-h") || cmd == QLatin1String("--help")
        || cmd == QLatin1String("help")) {
        printUsage();
        return kOk;
    }
    if (cmd == QLatin1String("-v") || cmd == QLatin1String("--version")) {
        sout() << "gitsmart-cli " << QCoreApplication::applicationVersion() << "\n";
        sout().flush();
        return kOk;
    }

    if (!GitService::isGitAvailable()) {
        serr() << "错误：未找到 git 可执行文件，请确认已安装并在 PATH 中。\n";
        serr().flush();
        return kEnvError;
    }

    // 子命令解析时把命令名当作 argv[0]，其余透传给对应处理函数。
    QStringList subArgs = args.mid(1);
    subArgs[0] = QStringLiteral("gitsmart-cli ") + cmd;

    if (cmd == QLatin1String("commit-msg")) return cmdCommitMsg(subArgs);
    if (cmd == QLatin1String("review"))     return cmdReview(subArgs);
    if (cmd == QLatin1String("ask"))        return cmdAsk(subArgs);
    if (cmd == QLatin1String("config"))     return cmdConfig(subArgs);

    serr() << "错误：未知命令 '" << cmd << "'。\n\n";
    serr().flush();
    printUsage();
    return kUsageError;
}

