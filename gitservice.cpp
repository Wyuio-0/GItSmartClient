#include "gitservice.h"

#include <QCoreApplication>
#include <QDir>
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

    if (remotes == nullptr) {
        return result;
    }

    const QStringList lines = result.standardOutput.split(QStringLiteral("\n"),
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
    return result;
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

    if (branches == nullptr) {
        return result;
    }

    const QStringList lines = result.standardOutput.split(QStringLiteral("\n"),
                                                            Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        BranchInfo info;
        QString name = line.trimmed();
        if (name.isEmpty()) {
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
    return result;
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
                                     remote.trimmed(),
                                     branchName.trimmed()});
}

GitService::Result GitService::setUpstreamBranch(const QString &repoPath,
                                                   const QString &remote,
                                                   const QString &branchName)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库。");
        return result;
    }
    const QString upstreamRef = remote.trimmed()
                                + QStringLiteral("/")
                                + branchName.trimmed();
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("branch"),
                                     QStringLiteral("--set-upstream-to"),
                                     upstreamRef});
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
