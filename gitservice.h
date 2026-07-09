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
