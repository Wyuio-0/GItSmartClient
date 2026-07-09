#ifndef GITSERVICE_H
#define GITSERVICE_H

#include <QChar>
#include <QString>
#include <QVector>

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
    static Result runGitCommand(const QString &workingDirectory,
                              const QStringList &arguments,
                              int timeoutMs = 30000);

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

    // 读取工作树全部文件状态（git status --porcelain=v1 --untracked-files=normal --ignored=no）。
    // 成功时 result.success == true，files 包含所有有状态的文件条目。
    // 若 directory 不是有效仓库，返回失败。
    static Result readFileStatus(const QString &repoPath,
                                  QVector<FileStatus> *files,
                                  QString *errorHint = nullptr);

private:
    static QString findGitExecutable();
};

#endif // GITSERVICE_H
