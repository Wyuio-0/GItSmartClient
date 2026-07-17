#include "gitservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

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
    env.insert(QStringLiteral("LC_CTYPE"), QStringLiteral("en_US.UTF-8"));
    env.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    process.setProcessEnvironment(env);

    if (!workingDirectory.isEmpty()) {
        process.setWorkingDirectory(workingDirectory);
    }

    // 在所有 git 命令前添加 -c 参数，强制 UTF-8 输出并关闭路径转义
    QStringList allArgs;
    allArgs << QStringLiteral("-c") << QStringLiteral("core.quotepath=false")
            << QStringLiteral("-c") << QStringLiteral("i18n.logoutputencoding=utf-8")
            << QStringLiteral("-c") << QStringLiteral("gui.encoding=utf-8");
    allArgs.append(arguments);

    process.start(executable, allArgs);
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
        result.standardOutput = QString::fromUtf8(process.readAllStandardOutput());
        result.standardError += QStringLiteral("\n")
                                + QString::fromUtf8(process.readAllStandardError());
        return result;
    }

    result.success = process.exitCode() == 0;
    result.standardOutput = QString::fromUtf8(process.readAllStandardOutput());
    result.standardError = QString::fromUtf8(process.readAllStandardError());
    return result;
}

QProcess *GitService::runGitCommandAsync(const QString &workingDirectory,
                                          const QStringList &arguments,
                                          QObject *parent,
                                          int timeoutMs)
{
    auto *proc = new QProcess(parent);
    const QString executable = findGitExecutable();
    if (executable.isEmpty()) {
        // Emit error later (async) so caller can handle it uniformly
        QTimer::singleShot(0, parent, [proc]() {
            proc->setProperty("gitError", QStringLiteral("未在系统路径中检测到 git 可执行文件。"));
            emit proc->errorOccurred(QProcess::FailedToStart);
        });
        return proc;
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LANG"), QStringLiteral("en_US.UTF-8"));
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("en_US.UTF-8"));
    proc->setProcessEnvironment(env);

    if (!workingDirectory.isEmpty()) {
        proc->setWorkingDirectory(workingDirectory);
    }

    // Auto-kill after timeout
    QTimer::singleShot(timeoutMs, proc, [proc]() {
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
        }
    });

    proc->start(executable, arguments);
    return proc;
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

    if (files != nullptr) {
        parseFileStatus(result.standardOutput, files);
    }
    return result;
}

void GitService::parseFileStatus(const QString &porcelainOutput,
                                  QVector<FileStatus> *files)
{
    if (files == nullptr) return;
    files->clear();

    const QStringList lines = porcelainOutput.split(QStringLiteral("\n"),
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

GitService::Result GitService::listRemotes(const QString &repoPath,
                                             QVector<RemoteInfo> *remotes,
                                             QString *errorHint)
{
    if (remotes != nullptr) {
        remotes->clear();
    }
    if (errorHint != nullptr) {
        errorHint->clear();
    }

    const Result result = runGitCommand(repoPath,
                                         QStringList{QStringLiteral("remote"),
                                                     QStringLiteral("-v")});
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = result.standardError.trimmed().isEmpty()
                             ? result.standardOutput.trimmed()
                             : result.standardError.trimmed();
        }
        return result;
    }

    if (remotes != nullptr) {
        parseRemotes(result.standardOutput, remotes);
    }
    return result;
}

void GitService::parseRemotes(const QString &remoteOutput,
                               QVector<RemoteInfo> *remotes)
{
    if (remotes == nullptr) return;
    remotes->clear();

    const QStringList lines = remoteOutput.split(QStringLiteral("\n"),
                                                   Qt::SkipEmptyParts);
    QMap<QString, RemoteInfo> infoMap;
    for (const QString &line : lines) {
        // 格式: <name>\t<url> (fetch)  或  <name>\t<url> (push)
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const int tabIdx = trimmed.indexOf(QLatin1Char('\t'));
        if (tabIdx < 0) {
            continue;
        }
        const QString name = trimmed.left(tabIdx);
        const QString rest = trimmed.mid(tabIdx + 1);
        const int parenIdx = rest.lastIndexOf(QLatin1Char('('));
        const QString url = parenIdx >= 0 ? rest.left(parenIdx).trimmed() : rest.trimmed();
        const bool isPush = rest.contains(QStringLiteral("(push)"));

        if (infoMap.contains(name)) {
            if (isPush) {
                infoMap[name].pushUrl = url;
            } else {
                infoMap[name].fetchUrl = url;
                if (infoMap[name].pushUrl.isEmpty()) {
                    infoMap[name].pushUrl = url;
                }
            }
        } else {
            RemoteInfo info;
            info.name = name;
            if (isPush) {
                info.pushUrl = url;
            } else {
                info.fetchUrl = url;
                info.pushUrl = url;
            }
            infoMap.insert(name, info);
        }
    }

    for (const RemoteInfo &info : infoMap) {
        remotes->append(info);
    }
}

GitService::Result GitService::addRemote(const QString &repoPath,
                                           const QString &name,
                                           const QString &url)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (name.trimmed().isEmpty() || url.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("远端名称和 URL 不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("remote"),
                                     QStringLiteral("add"),
                                     name.trimmed(),
                                     url.trimmed()});
}

GitService::Result GitService::removeRemote(const QString &repoPath,
                                              const QString &name)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (name.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("远端名称不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("remote"),
                                     QStringLiteral("remove"),
                                     name.trimmed()});
}

GitService::Result GitService::listBranches(const QString &repoPath,
                                              QVector<BranchInfo> *branches,
                                              QString *errorHint)
{
    if (branches != nullptr) {
        branches->clear();
    }
    if (errorHint != nullptr) {
        errorHint->clear();
    }

    const Result result = runGitCommand(repoPath,
                                         QStringList{QStringLiteral("branch"),
                                                     QStringLiteral("-a")});
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = result.standardError.trimmed().isEmpty()
                             ? result.standardOutput.trimmed()
                             : result.standardError.trimmed();
        }
        return result;
    }

    if (branches != nullptr) {
        parseBranches(result.standardOutput, branches);
    }
    return result;
}

void GitService::parseBranches(const QString &branchOutput,
                                QVector<BranchInfo> *branches)
{
    if (branches == nullptr) return;
    branches->clear();

    const QStringList lines = branchOutput.split(QStringLiteral("\n"),
                                                  Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        BranchInfo info;
        QString name = line.trimmed();
        if (name.isEmpty()) {
            continue;
        }
        // 跳过符号引用行，如 "remotes/origin/HEAD -> origin/main"，避免生成伪分支条目。
        if (name.contains(QStringLiteral(" -> "))) {
            continue;
        }
        // 当前分支标记：* 开头
        if (name.startsWith(QLatin1Char('*'))) {
            info.isCurrent = true;
            name = name.mid(1).trimmed();
        }
        // 远程分支标记：remotes/ 前缀
        if (name.startsWith(QStringLiteral("remotes/"))) {
            info.isRemote = true;
            name = name.mid(QStringLiteral("remotes/").size());
        }
        info.name = name;
        branches->append(info);
    }
}

GitService::Result GitService::switchBranch(const QString &repoPath,
                                              const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (branchName.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("分支名不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("checkout"),
                                     branchName.trimmed()});
}

GitService::Result GitService::createBranch(const QString &repoPath,
                                              const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (branchName.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("分支名不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("branch"),
                                     branchName.trimmed()});
}

GitService::Result GitService::deleteBranch(const QString &repoPath,
                                              const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (branchName.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("分支名不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("branch"),
                                     QStringLiteral("-d"),
                                     branchName.trimmed()});
}

GitService::Result GitService::pushBranch(const QString &repoPath,
                                            const QString &remote,
                                            const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("push"),
                                     QStringLiteral("-u"),
                                     remote.trimmed(),
                                     branchName.trimmed()});
}

GitService::Result GitService::setUpstreamBranch(const QString &repoPath,
                                                   const QString &upstreamRef,
                                                   const QString &localBranch)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    // 显式传入本地分支时，将上游设置到该分支；否则沿用默认（当前 HEAD 分支）。
    QStringList args{QStringLiteral("branch"),
                     QStringLiteral("--set-upstream-to"),
                     upstreamRef.trimmed()};
    if (!localBranch.trimmed().isEmpty()) {
        args << localBranch.trimmed();
    }
    return runGitCommand(repoPath, args);
}

QString GitService::getCurrentUpstream(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        return QString();
    }
    const Result result = runGitCommand(
        repoPath,
        QStringList{QStringLiteral("rev-parse"),
                    QStringLiteral("--abbrev-ref"),
                    QStringLiteral("--symbolic-full-name"),
                    QStringLiteral("@{u}")});
    if (!result.success) {
        return QString();
    }
    const QString upstream = result.standardOutput.trimmed();
    return upstream.isEmpty() ? QString() : upstream;
}

GitService::Result GitService::fetchRemote(const QString &repoPath, const QString &remote)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    QStringList args;
    if (remote.trimmed().isEmpty()) {
        args << QStringLiteral("fetch") << QStringLiteral("--all");
    } else {
        args << QStringLiteral("fetch") << remote.trimmed();
    }
    return runGitCommand(repoPath, args);
}

GitService::Result GitService::mergeBranch(const QString &repoPath, const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (branchName.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("分支名不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("merge"),
                                     QStringLiteral("--no-edit"),
                                     branchName.trimmed()});
}

GitService::Result GitService::abortMerge(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("merge"),
                                     QStringLiteral("--abort")});
}

bool GitService::isMergeInProgress(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        return false;
    }
    const Result result = runGitCommand(
        repoPath,
        QStringList{QStringLiteral("rev-parse"),
                    QStringLiteral("--verify"),
                    QStringLiteral("-q"),
                    QStringLiteral("MERGE_HEAD")},
        3000);
    return result.success;
}

GitService::Result GitService::listConflictedFiles(const QString &repoPath,
                                                    QStringList *files)
{
    if (files != nullptr) {
        files->clear();
    }
    Result result;
    if (repoPath.isEmpty()) {
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    // git diff --name-only --diff-filter=U 列出未合并（冲突）文件。
    result = runGitCommand(repoPath,
                           QStringList{QStringLiteral("diff"),
                                       QStringLiteral("--name-only"),
                                       QStringLiteral("--diff-filter=U")},
                           5000);
    if (!result.success || files == nullptr) {
        return result;
    }
    const QStringList lines = result.standardOutput.split(QLatin1Char('\n'),
                                                          Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            files->append(trimmed);
        }
    }
    return result;
}

bool GitService::hasConflicts(const QString &repoPath)
{
    QStringList files;
    const Result result = listConflictedFiles(repoPath, &files);
    return result.success && !files.isEmpty();
}

QString GitService::getConflictContent(const QString &repoPath,
                                       const QString &filePath)
{
    if (repoPath.isEmpty() || filePath.isEmpty()) {
        return QString();
    }
    QFile file(repoPath + QLatin1Char('/') + filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    const QString content = QString::fromUtf8(file.readAll());
    file.close();
    return content;
}

GitService::Result GitService::getConflictFiles(const QString &repoPath,
                                                  QStringList *files,
                                                  QString *errorHint)
{
    if (files != nullptr) {
        files->clear();
    }
    if (errorHint != nullptr) {
        errorHint->clear();
    }
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    const Result result = runGitCommand(repoPath,
        QStringList{QStringLiteral("diff"),
                    QStringLiteral("--name-only"),
                    QStringLiteral("--diff-filter=U")},
        10000);
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = result.standardError;
        }
        return result;
    }

    if (files != nullptr) {
        const QStringList lines = result.standardOutput.split(
            QStringLiteral("\n"), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                files->append(trimmed);
            }
        }
    }
    return result;
}

GitService::ConflictVersions GitService::getConflictVersions(
    const QString &repoPath, const QString &filePath)
{
    ConflictVersions versions;

    const Result baseResult = runGitCommand(repoPath,
        QStringList{QStringLiteral("show"), QStringLiteral(":1:") + filePath}, 5000);
    if (baseResult.success) {
        versions.base = baseResult.standardOutput;
    }

    const Result oursResult = runGitCommand(repoPath,
        QStringList{QStringLiteral("show"), QStringLiteral(":2:") + filePath}, 5000);
    if (oursResult.success) {
        versions.ours = oursResult.standardOutput;
    }

    const Result theirsResult = runGitCommand(repoPath,
        QStringList{QStringLiteral("show"), QStringLiteral(":3:") + filePath}, 5000);
    if (theirsResult.success) {
        versions.theirs = theirsResult.standardOutput;
    }

    return versions;
}

GitService::Result GitService::resolveConflictFile(const QString &repoPath,
                                                     const QString &filePath,
                                                     const QString &resolvedContent)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    const QString fullPath = repoPath + QStringLiteral("/") + filePath;
    QFile file(fullPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("无法写入文件：%1").arg(fullPath);
        return result;
    }

    file.write(resolvedContent.toUtf8());
    file.close();

    // git add 标记为已解决
    const Result addResult = runGitCommand(repoPath,
        QStringList{QStringLiteral("add"), QStringLiteral("--"), filePath}, 5000);
    return addResult;
}

GitService::Result GitService::pullBranch(const QString &repoPath,
                                           const QString &remote,
                                           const QString &branch)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    QStringList args;
    args << QStringLiteral("pull") << QStringLiteral("--no-edit");

    if (!remote.trimmed().isEmpty()) {
        args << remote.trimmed();
        if (!branch.trimmed().isEmpty()) {
            args << branch.trimmed();
        }
    }

    return runGitCommand(repoPath, args, 120000);
}

// ── Stash 操作 ──

GitService::Result GitService::stashPush(const QString &repoPath, const QString &message)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    QStringList args;
    args << QStringLiteral("stash") << QStringLiteral("push");
    if (!message.trimmed().isEmpty()) {
        args << QStringLiteral("-m") << message.trimmed();
    }
    return runGitCommand(repoPath, args);
}

GitService::Result GitService::stashPop(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("stash"), QStringLiteral("pop")});
}

GitService::Result GitService::stashList(const QString &repoPath, QStringList *stashes)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    const Result r = runGitCommand(repoPath,
                                    QStringList{QStringLiteral("stash"), QStringLiteral("list")});
    if (stashes != nullptr && r.success) {
        *stashes = r.standardOutput.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    }
    return r;
}

// ── 文件 Diff & 提交历史 ──

GitService::Result GitService::getFileDiff(const QString &repoPath,
                                            const QString &filePath,
                                            bool staged)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }

    if (filePath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("文件路径为空。");
        return result;
    }

    QStringList args;
    args << QStringLiteral("diff");
    if (staged) {
        args << QStringLiteral("--cached");
    }
    args << QStringLiteral("--") << filePath;

    return runGitCommand(repoPath, args, 10000);
}

GitService::Result GitService::getCommitLog(const QString &repoPath,
                                             QVector<CommitInfo> *commits,
                                             int maxCount,
                                             QString *errorHint,
                                             bool allBranches)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        if (errorHint != nullptr) {
            *errorHint = QStringLiteral("请先打开一个 Git 仓库。");
        }
        return result;
    }

    // 使用指定格式输出，便于解析
    // %H=完整hash %h=短hash %an=作者 %ae=邮箱 %ad=日期 %s=标题 %b=正文
    // 用特殊分隔符分隔字段和提交
    const QString sep = QStringLiteral("\x1f");   // 字段分隔符（Unit Separator）
    const QString commitSep = QStringLiteral("\x1e"); // 提交分隔符（Record Separator）

    // 字段顺序：%H hash %h 短hash %an 作者 %ae 邮箱 %ad 日期 %ar 相对日期
    //           %P 父提交 %D 引用装饰 %s 标题 %b 正文
    QString format = QStringLiteral("%H%1%h%1%an%1%ae%1%ad%1%ar%1%P%1%D%1%s%1%b%2")
                         .arg(sep, commitSep);

    QStringList args;
    args << QStringLiteral("log")
         << QStringLiteral("--pretty=format:") + format
         << QStringLiteral("--date=iso");

    if (allBranches) {
        // 图谱视图：展示所有分支/标签，并按拓扑+日期排序，保证父提交在子提交之后。
        args << QStringLiteral("--all")
             << QStringLiteral("--topo-order")
             << QStringLiteral("--decorate=short");
    }

    if (maxCount > 0) {
        args << QStringLiteral("-n") << QString::number(maxCount);
    }

    Result result = runGitCommand(repoPath, args, 10000);
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = QStringLiteral("git log 执行失败。");
        }
        return result;
    }

    if (commits == nullptr) {
        return result;
    }

    if (commits != nullptr) {
        parseCommitLog(result.standardOutput, commits);
    }
    return result;
}

void GitService::parseCommitLog(const QString &logOutput,
                                 QVector<CommitInfo> *commits)
{
    if (commits == nullptr) return;
    commits->clear();

    if (logOutput.isEmpty()) return;

    const QString sep = QStringLiteral("\x1f");
    const QString commitSep = QStringLiteral("\x1e");

    const QStringList commitBlocks = logOutput.split(commitSep, Qt::SkipEmptyParts);
    for (const QString &block : commitBlocks) {
        const QStringList fields = block.split(sep);
        if (fields.size() < 9) {
            continue;
        }
        CommitInfo commit;
        commit.hash = fields[0].trimmed();
        commit.shortHash = fields[1].trimmed();
        commit.author = fields[2].trimmed();
        commit.email = fields[3].trimmed();
        commit.date = fields[4].trimmed();
        commit.relativeDate = fields[5].trimmed();

        const QString parentField = fields[6].trimmed();
        if (!parentField.isEmpty()) {
            commit.parents = parentField.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        }

        const QString refField = fields[7].trimmed();
        if (!refField.isEmpty()) {
            const QStringList rawRefs = refField.split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (const QString &r : rawRefs) {
                const QString ref = r.trimmed();
                if (!ref.isEmpty()) {
                    commit.refs.append(ref);
                }
            }
        }

        commit.message = fields[8].trimmed();
        commit.fullMessage = commit.message;
        if (fields.size() >= 10) {
            const QString &body = fields[9];
            if (!body.trimmed().isEmpty()) {
                commit.fullMessage += QStringLiteral("\n\n") + body.trimmed();
            }
        }
        commits->append(commit);
    }
}

GitService::Result GitService::getCommitDetail(const QString &repoPath,
                                                const QString &commitHash,
                                                CommitInfo *commit,
                                                QString *errorHint)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        if (errorHint != nullptr) {
            *errorHint = QStringLiteral("请先打开一个 Git 仓库。");
        }
        return result;
    }
    if (commitHash.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("提交 hash 为空。");
        return result;
    }

    const QString sep = QStringLiteral("\x1f");
    QString format = QStringLiteral("%H%1%h%1%an%1%ae%1%ad%1%s%1%b")
                         .arg(sep);

    QStringList args;
    args << QStringLiteral("show")
         << QStringLiteral("-s")
         << QStringLiteral("--pretty=format:") + format
         << QStringLiteral("--date=iso")
         << commitHash;

    Result result = runGitCommand(repoPath, args, 5000);
    if (!result.success) {
        if (errorHint != nullptr) {
            *errorHint = QStringLiteral("git show 执行失败。");
        }
        return result;
    }

    if (commit == nullptr) {
        return result;
    }

    QString output = result.standardOutput.trimmed();
    QStringList fields = output.split(sep);
    if (fields.size() >= 6) {
        commit->hash = fields[0].trimmed();
        commit->shortHash = fields[1].trimmed();
        commit->author = fields[2].trimmed();
        commit->email = fields[3].trimmed();
        commit->date = fields[4].trimmed();
        commit->message = fields[5].trimmed();
        commit->fullMessage = commit->message;
        if (fields.size() >= 7) {
            const QString &body = fields[6];
            if (!body.trimmed().isEmpty()) {
                commit->fullMessage += QStringLiteral("\n\n") + body.trimmed();
            }
        }
    }

    return result;
}

GitService::Result GitService::getCommitDiff(const QString &repoPath,
                                              const QString &commitHash)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    if (commitHash.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("提交 hash 为空。");
        return result;
    }

    QStringList args;
    args << QStringLiteral("show")
         << commitHash;

    return runGitCommand(repoPath, args, 15000);
}