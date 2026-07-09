#include "gitservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace {

constexpr const char *kGitExecutableNames[] = {
    "git",
    "git.exe"
};

QString searchGitInPath()
{
    const QString candidate = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (!candidate.isEmpty()) {
        return candidate;
    }
    return QString();
}

} // namespace

QString GitService::Result::toString() const
{
    QString text;
    if (success) {
        text = QStringLiteral("执行成功");
        if (!standardOutput.trimmed().isEmpty()) {
            text += QStringLiteral("：") + standardOutput.trimmed();
        }
    } else {
        text = QStringLiteral("执行失败");
        if (!standardError.trimmed().isEmpty()) {
            text += QStringLiteral("：") + standardError.trimmed();
        } else if (!standardOutput.trimmed().isEmpty()) {
            text += QStringLiteral("：") + standardOutput.trimmed();
        }
    }
    return text;
}

GitService::GitService() = default;

QString GitService::findGitExecutable()
{
    const QString pathHit = searchGitInPath();
    if (!pathHit.isEmpty()) {
        return pathHit;
    }

    for (const char *name : kGitExecutableNames) {
        const QString candidate = QStandardPaths::findExecutable(QString::fromLatin1(name));
        if (!candidate.isEmpty()) {
            return candidate;
        }
    }

    return QString();
}

bool GitService::isInsideGitRepository(const QString &directory)
{
    const QFileInfo dirInfo(directory);
    if (directory.isEmpty() || !dirInfo.exists() || !dirInfo.isDir()) {
        return false;
    }

    const Result result = runGitCommand(dirInfo.absoluteFilePath(),
                                        QStringList{QStringLiteral("rev-parse"),
                                                    QStringLiteral("--is-inside-work-tree")},
                                        3000);
    if (!result.success) {
        return false;
    }
    return result.standardOutput.trimmed().compare(QStringLiteral("true"),
                                                   Qt::CaseInsensitive) == 0;
}

bool GitService::isGitAvailable()
{
    const QString executable = findGitExecutable();
    if (executable.isEmpty()) {
        return false;
    }

    QProcess process;
    process.start(executable, QStringList{QStringLiteral("--version")});
    if (!process.waitForStarted(3000)) {
        return false;
    }
    process.closeWriteChannel();
    if (!process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    return process.exitCode() == 0;
}

GitService::Result GitService::runGitCommand(const QString &workingDirectory,
                                             const QStringList &arguments,
                                             int timeoutMs)
{
    Result result;
    const QString executable = findGitExecutable();
    if (executable.isEmpty()) {
        result.success = false;
        result.standardError = QStringLiteral("未在系统路径中检测到 git 可执行文件，请先安装 Git。");
        return result;
    }

    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LANG"), QStringLiteral("en_US.UTF-8"));
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("en_US.UTF-8"));
    process.setProcessEnvironment(env);

    if (!workingDirectory.isEmpty()) {
        process.setWorkingDirectory(workingDirectory);
    }

    process.start(executable, arguments);
    if (!process.waitForStarted(timeoutMs)) {
        result.success = false;
        result.standardError = QStringLiteral("无法启动 git 进程：%1").arg(process.errorString());
        return result;
    }

    process.closeWriteChannel();
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        result.success = false;
        result.standardError = QStringLiteral("git 命令执行超时。");
        result.standardOutput = QString::fromLocal8Bit(process.readAllStandardOutput());
        result.standardError += QStringLiteral("\n")
                                + QString::fromLocal8Bit(process.readAllStandardError());
        return result;
    }

    result.success = process.exitCode() == 0;
    result.standardOutput = QString::fromLocal8Bit(process.readAllStandardOutput());
    result.standardError = QString::fromLocal8Bit(process.readAllStandardError());
    return result;
}

GitService::Result GitService::initRepository(const QString &directory)
{
    const QFileInfo dirInfo(directory);
    if (directory.isEmpty() || !dirInfo.exists()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("目标目录不存在：%1").arg(directory);
        return result;
    }

    return runGitCommand(dirInfo.absoluteFilePath(), QStringList{QStringLiteral("init")});
}

GitService::Result GitService::initBareRepository(const QString &directory)
{
    const QFileInfo dirInfo(directory);
    if (directory.isEmpty() || !dirInfo.exists()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("目标目录不存在：%1").arg(directory);
        return result;
    }

    return runGitCommand(dirInfo.absoluteFilePath(),
                         QStringList{QStringLiteral("init"), QStringLiteral("--bare")});
}

GitService::Result GitService::addAll(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库，无法执行 git add .");
        return result;
    }
    return runGitCommand(repoPath, QStringList{QStringLiteral("add"), QStringLiteral(".")});
}

GitService::Result GitService::commit(const QString &repoPath, const QString &message)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库，无法执行 git commit。");
        return result;
    }
    if (message.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("提交信息不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("commit"),
                                     QStringLiteral("-m"),
                                     message});
}

GitService::Result GitService::readFileStatus(const QString &repoPath,
                                               QVector<FileStatus> *files,
                                               QString *errorHint)
{
    if (files != nullptr) {
        files->clear();
    }
    if (errorHint != nullptr) {
        errorHint->clear();
    }

    Result result = runGitCommand(repoPath,
                                  QStringList{
                                      QStringLiteral("status"),
                                      QStringLiteral("--porcelain=v1"),
                                      QStringLiteral("--untracked-files=normal"),
                                      QStringLiteral("--ignored=no")
                                  });
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = result.standardError.trimmed().isEmpty()
                             ? result.standardOutput.trimmed()
                             : result.standardError.trimmed();
        }
        return result;
    }

    if (files == nullptr) {
        return result;
    }

    const QStringList lines = result.standardOutput.split(QStringLiteral("\n"),
                                                            Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.size() < 3) {
            continue;
        }
        const QChar x = line.at(0);
        const QChar y = line.at(1);
        // 第三字符为空格，跳过。对于 `R` / `C` 状态，格式为 `XY old_path -> new_path`。
        QString path = line.mid(3);
        const int arrowIdx = path.indexOf(QStringLiteral(" -> "));
        if (arrowIdx >= 0) {
            path = path.mid(arrowIdx + 4);
        }
        // 忽略被引号包裹的转义路径（简化处理：直接去掉首尾双引号）。
        if (path.startsWith(QChar('"')) && path.endsWith(QChar('"')) && path.size() >= 2) {
            path = path.mid(1, path.size() - 2);
        }
        if (path.isEmpty()) {
            continue;
        }
        files->append(FileStatus{path, x, y});
    }
    return result;
}

GitService::Result GitService::listTrackedFiles(const QString &repoPath,
                                                  QVector<FileStatus> *files,
                                                  QString *errorHint)
{
    if (files != nullptr) {
        files->clear();
    }
    if (errorHint != nullptr) {
        errorHint->clear();
    }

    Result result = runGitCommand(repoPath,
                                  QStringList{QStringLiteral("ls-files")});
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = result.standardError.trimmed().isEmpty()
                             ? result.standardOutput.trimmed()
                             : result.standardError.trimmed();
        }
        return result;
    }

    if (files == nullptr) {
        return result;
    }

    const QStringList lines = result.standardOutput.split(QStringLiteral("\n"),
                                                            Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QString path = line.trimmed();
        if (path.isEmpty()) {
            continue;
        }
        // 无变更的已跟踪文件：xStatus 和 yStatus 均为空格
        files->append(FileStatus{path, QChar(' '), QChar(' ')});
    }
    return result;
}

QString GitService::getCurrentBranch(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        return QString();
    }
    const Result result = runGitCommand(repoPath,
                                         QStringList{QStringLiteral("rev-parse"),
                                                     QStringLiteral("--abbrev-ref"),
                                                     QStringLiteral("HEAD")},
                                         3000);
    if (!result.success) {
        return QString();
    }
    const QString branch = result.standardOutput.trimmed();
    if (branch.compare(QStringLiteral("HEAD"), Qt::CaseInsensitive) == 0) {
        return QString();
    }
    return branch;
}
