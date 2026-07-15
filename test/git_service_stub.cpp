/// GitService 桩模块
///
/// 测试文件在编译时需要 GitService 符号，
/// 但我们只测纯函数（buildAIRequest / parseAIResponse），
/// 不需要真正执行 git 命令，所以提供空实现让链接通过即可。

#include "gitservice.h"

#include <QStringList>

// ── conflict_resolver 需要 ──

GitService::Result GitService::getConflictFiles(const QString &repoPath,
                                                QStringList *conflictPaths,
                                                QString *error)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(conflictPaths);
    Q_UNUSED(error);
    return Result{false, QString(), QString()};
}

GitService::ConflictVersions GitService::getConflictVersions(const QString &repoPath,
                                                             const QString &filePath)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(filePath);
    return ConflictVersions{};
}

// ── conversational_git 需要 ──

QString GitService::getCurrentBranch(const QString &repoPath)
{
    Q_UNUSED(repoPath);
    return QStringLiteral("main");
}

QString GitService::getCurrentUpstream(const QString &repoPath)
{
    Q_UNUSED(repoPath);
    return QStringLiteral("origin/main");
}

GitService::Result GitService::listBranches(const QString &repoPath,
                                            QVector<BranchInfo> *branches,
                                            QString *errorHint)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(branches);
    Q_UNUSED(errorHint);
    return Result{true, QString(), QString()};
}

GitService::Result GitService::listRemotes(const QString &repoPath,
                                           QVector<RemoteInfo> *remotes,
                                           QString *errorHint)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(remotes);
    Q_UNUSED(errorHint);
    return Result{true, QString(), QString()};
}

GitService::Result GitService::getCommitLog(const QString &repoPath,
                                            QVector<CommitInfo> *commits,
                                            int maxCount,
                                            QString *errorHint,
                                            bool allBranches)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(commits);
    Q_UNUSED(maxCount);
    Q_UNUSED(errorHint);
    Q_UNUSED(allBranches);
    return Result{true, QString(), QString()};
}

GitService::Result GitService::readFileStatus(const QString &repoPath,
                                              QVector<FileStatus> *files,
                                              QString *errorHint)
{
    Q_UNUSED(repoPath);
    Q_UNUSED(files);
    Q_UNUSED(errorHint);
    return Result{true, QString(), QString()};
}
