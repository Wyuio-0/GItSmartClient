#ifndef CONFLICT_RESOLVER_H
#define CONFLICT_RESOLVER_H

#include <QMap>
#include <QString>
#include <QVector>

// 单个冲突块
struct ConflictBlock {
    int index;             // 在当前文件中的序号（从 0 开始）
    int startLine;         // <<<<<<< 所在行号（1-based）
    int endLine;           // >>>>>>> 所在行号（1-based）
    QString oursContent;   // <<<<<<< 和 ======= 之间的内容
    QString theirsContent; // ======= 和 >>>>>>> 之间的内容
    QString labelOurs;     // <<<<<<< 后面的标记
    QString labelTheirs;   // >>>>>>> 后面的标记
};

// 一个冲突文件的完整信息
struct ConflictFile {
    QString filePath;
    QString fullContent;   // 包含冲突标记的完整文件内容
    QString baseContent;   // :1:file（共同祖先）
    QString oursContent;   // :2:file（当前版本）
    QString theirsContent; // :3:file（合并版本）
    QVector<ConflictBlock> blocks;
};

// AI 对单个冲突块的建议
struct ConflictResolution {
    QString filePath;
    int blockIndex;
    QString resolvedCode;
    QString reason;
    bool accepted = false;
};

class ConflictResolver
{
public:
    static QVector<ConflictFile> detectConflicts(const QString &repoPath,
                                                   QString *error = nullptr);

    static QString buildAIRequest(const QVector<ConflictFile> &files,
                                   const QString &userIntent);

    // 返回解析出的 resolution，失败返回空列表
    static QVector<ConflictResolution> parseAIResponse(
        const QString &jsonResponse,
        const QVector<ConflictFile> &files);

    // 将已接受的 resolution 应用到文件，返回无冲突的完整文件内容
    static QString applyResolutions(const ConflictFile &file,
                                     const QVector<ConflictResolution> &accepted);

    /// 解析文件内容中的冲突标记（<<<<<<<  =======  >>>>>>>），返回冲突块列表。
    /// 纯字符串操作，不依赖 Git 或文件系统。
    static QVector<ConflictBlock> parseConflictMarkers(const QString &content);
};

#endif // CONFLICT_RESOLVER_H
