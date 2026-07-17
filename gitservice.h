#ifndef GITSERVICE_H
#define GITSERVICE_H

#include <QChar>
#include <QString>
#include <QVector>

class QProcess;

class GitService
{
public:
    struct Result {
        bool success = false;
        QString standardOutput;
        QString standardError;
        QString toString() const;
    };

    struct FileStatus {
        QString path;          // 相对于仓库根目录的文件路径
        QChar xStatus;         // 索引（暂存区）状态
        QChar yStatus;         // 工作树状态
    };

    GitService();

    static bool isGitAvailable();
    static bool isInsideGitRepository(const QString &directory);

    // 同步执行 git 命令，返回执行结果。
    static Result runGitCommand(const QString &workingDirectory,
                              const QStringList &arguments,
                              int timeoutMs = 30000);

    // 异步执行 git 命令：返回 QProcess 指针，调用方连接 finished 信号后自行读取输出。
    // 超时时间过后自动终止进程。parent 控制进程的生命周期。
    static QProcess *runGitCommandAsync(const QString &workingDirectory,
                                        const QStringList &arguments,
                                        QObject *parent = nullptr,
                                        int timeoutMs = 120000);

    Result initRepository(const QString &directory);
    Result initBareRepository(const QString &directory);

    // 对工作区执行 ``git add .``，把所有变更/新增文件加入暂存区。
    static Result addAll(const QString &repoPath);

    // 执行 ``git commit -m <message>``，把暂存区内容提交到本地仓库。
    // message 为空时提交失败。
    static Result commit(const QString &repoPath, const QString &message);

    // 读取仓库所有已跟踪文件（git ls-files），不包含未跟踪文件。
    // 成功时 files 包含所有已跟踪文件，xStatus/yStatus 均为 ' '（空格，表示无变更）。
    static Result listTrackedFiles(const QString &repoPath,
                                    QVector<FileStatus> *files,
                                    QString *errorHint = nullptr);

    // 读取当前分支名（git rev-parse --abbrev-ref HEAD）。
    // 成功时返回分支名；若不在仓库中或 detached HEAD 则返回空串。
    static QString getCurrentBranch(const QString &repoPath);

    // 远端仓库操作
    // 列出所有远端仓库（git remote -v），返回 {name, (fetchUrl, pushUrl)} 列表。
    struct RemoteInfo {
        QString name;
        QString fetchUrl;
        QString pushUrl;
    };
    static Result listRemotes(const QString &repoPath,
                               QVector<RemoteInfo> *remotes,
                               QString *errorHint = nullptr);

    // 添加远端仓库（git remote add <name> <url>）。
    static Result addRemote(const QString &repoPath,
                             const QString &name,
                             const QString &url);

    // 删除远端仓库（git remote remove <name>）。
    static Result removeRemote(const QString &repoPath, const QString &name);

    // 分支操作
    struct BranchInfo {
        QString name;
        bool isCurrent = false;
        bool isRemote = false;
    };
    // 列出所有分支（git branch -a），返回本地 + 远程分支列表。
    static Result listBranches(const QString &repoPath,
                                QVector<BranchInfo> *branches,
                                QString *errorHint = nullptr);

    // 切换到指定分支（git checkout <branch>）。
    static Result switchBranch(const QString &repoPath, const QString &branchName);

    // 创建本地分支（git branch <name>）。
    static Result createBranch(const QString &repoPath, const QString &branchName);

    // 删除本地分支（git branch -d <name>，安全删除）。
    static Result deleteBranch(const QString &repoPath, const QString &branchName);

    // 推送当前分支到远端（git push <remote> <branch>）。
    static Result pushBranch(const QString &repoPath,
                              const QString &remote,
                              const QString &branchName);

    // 设置本地分支的上游跟踪（git branch --set-upstream-to=<remote>/<branch>）。
    static Result setUpstreamBranch(const QString &repoPath,
                                     const QString &upstreamRef,
                                     const QString &localBranch = QString());

    // 获取当前分支的上游跟踪（git rev-parse --abbrev-ref --symbolic-full-name @{u}）。
    // 成功返回形如 "origin/main" 的字符串，无上游或失败返回空串。
    static QString getCurrentUpstream(const QString &repoPath);

    // 从远端获取更新（git fetch <remote>）。
    // 不传 remote 时对所有远端执行 fetch --all。
    static Result fetchRemote(const QString &repoPath, const QString &remote = QString());

    // 合并指定分支到当前分支（git merge <branch>）。
    // branchName 可以是本地分支名或远程分支名（如 origin/main）。
    static Result mergeBranch(const QString &repoPath, const QString &branchName);

    // 中止当前合并（git merge --abort）。
    static Result abortMerge(const QString &repoPath);

    // 检查是否存在未完成的合并（MERGE_HEAD 是否存在）。
    static bool isMergeInProgress(const QString &repoPath);

    // 列出当前处于冲突（未合并）状态的文件（git diff --name-only --diff-filter=U）。
    // 成功时 files 为冲突文件相对路径列表；无冲突时为空列表。
    static Result listConflictedFiles(const QString &repoPath, QStringList *files);

    // 是否存在任何冲突（未合并）文件。
    static bool hasConflicts(const QString &repoPath);

    // 读取冲突文件在工作区中的完整内容（含 <<<<<<< / ======= / >>>>>>> 标记）。
    // 返回文件原始文本；读取失败返回空串。
    static QString getConflictContent(const QString &repoPath, const QString &filePath);

    // 列出所有存在冲突的文件（git diff --name-only --diff-filter=U）。
    static Result getConflictFiles(const QString &repoPath,
                                    QStringList *files,
                                    QString *errorHint = nullptr);

    // 获取冲突文件的三个版本（:1:file / :2:file / :3:file）。
    struct ConflictVersions {
        QString base;    // :1:file（共同祖先）
        QString ours;    // :2:file（当前分支 / HEAD）
        QString theirs;  // :3:file（合并进来的分支）
    };
    static ConflictVersions getConflictVersions(const QString &repoPath,
                                                 const QString &filePath);

    // 写入冲突解决结果并暂存（write + git add）。
    static Result resolveConflictFile(const QString &repoPath,
                                       const QString &filePath,
                                       const QString &resolvedContent);

    // 从远端拉取更新（git pull <remote> <branch>）。
    // 不传参数时使用当前分支的上游跟踪。
    static Result pullBranch(const QString &repoPath,
                              const QString &remote = QString(),
                              const QString &branch = QString());

    // ── Stash 操作 ──
    // 暂存当前工作区修改（git stash push）。
    // message 为空时使用自动生成的消息。
    static Result stashPush(const QString &repoPath, const QString &message = QString());

    // 弹出最近一次 stash（git stash pop）。
    static Result stashPop(const QString &repoPath);

    // 列出所有 stash（git stash list），每行一条。
    static Result stashList(const QString &repoPath, QStringList *stashes);

    // 获取指定文件的 diff 内容（git diff -- <file>）。
    // 对于已暂存的文件，使用 --cached 参数。
    // staged: true 表示查看暂存区与 HEAD 的差异，false 表示查看工作区与暂存区的差异。
    static Result getFileDiff(const QString &repoPath,
                               const QString &filePath,
                               bool staged = false);

    // 提交历史
    struct CommitInfo {
        QString hash;          // 完整 hash
        QString shortHash;     // 短 hash（7位）
        QString author;        // 作者
        QString email;         // 邮箱
        QString date;          // 日期时间
        QString relativeDate;  // 相对日期（如 “3 天前”）
        QString message;       // 提交说明（第一行）
        QString fullMessage;   // 完整提交说明
        QStringList parents;   // 父提交完整 hash 列表（合并提交有多个）
        QStringList refs;      // 引用装饰（分支/标签/HEAD），来自 %D
    };
    // 获取提交历史列表（git log）。
    // maxCount: 最大返回条数，-1 表示不限制。
    // allBranches: true 时使用 --all，展示所有分支与标签（用于图谱视图）。
    static Result getCommitLog(const QString &repoPath,
                                QVector<CommitInfo> *commits,
                                int maxCount = 50,
                                QString *errorHint = nullptr,
                                bool allBranches = false);

    // 获取指定提交的详情（git show --stat <hash>）。
    static Result getCommitDetail(const QString &repoPath,
                                   const QString &commitHash,
                                   CommitInfo *commit,
                                   QString *errorHint = nullptr);

    // 获取指定提交的 diff 内容（git show <hash>）。
    static Result getCommitDiff(const QString &repoPath,
                                 const QString &commitHash);

    // 读取工作树全部文件状态（git status --porcelain=v1 --untracked-files=normal --ignored=no）。
    // 成功时 result.success == true，files 包含所有有状态的文件条目。
    // 若 directory 不是有效仓库，返回失败。
    static Result readFileStatus(const QString &repoPath,
                                  QVector<FileStatus> *files,
                                  QString *errorHint = nullptr);

    // ── 纯解析函数（供测试使用，不依赖实际 git 执行） ──

    /// 解析 ``git status --porcelain=v1`` 输出，填充 files 列表。
    static void parseFileStatus(const QString &porcelainOutput,
                                QVector<FileStatus> *files);

    /// 解析 ``git remote -v`` 输出，填充 remotes 列表。
    static void parseRemotes(const QString &remoteOutput,
                              QVector<RemoteInfo> *remotes);

    /// 解析 ``git branch -a`` 输出，填充 branches 列表。
    static void parseBranches(const QString &branchOutput,
                               QVector<BranchInfo> *branches);

    /// 解析 ``git log --pretty=format:...`` 输出（特殊分隔符格式），填充 commits 列表。
    /// 分隔符：字段 \x1f，提交 \x1e。
    static void parseCommitLog(const QString &logOutput,
                                QVector<CommitInfo> *commits);

private:
    static QString findGitExecutable();
};

#endif // GITSERVICE_H