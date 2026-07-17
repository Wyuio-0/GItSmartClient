#include "conflict_resolver.h"
#include "gitservice.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QTextStream>

// ═══════════════════════════════════════════════════════════════════
//  解析文件的冲突标记（<<<<<<< ======= >>>>>>>）
// ═══════════════════════════════════════════════════════════════════

QVector<ConflictBlock> ConflictResolver::parseConflictMarkers(const QString &content)
{
    QVector<ConflictBlock> blocks;
    const QStringList lines = content.split(QStringLiteral("\n"));

    enum { Normal, InOurs, InTheirs };
    int state = Normal;
    int blockIndex = 0;
    int startLine = 0;
    QString labelOurs, labelTheirs;
    QStringList oursLines, theirsLines;

    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();

        if (trimmed.startsWith(QStringLiteral("<<<<<<<"))) {
            state = InOurs;
            startLine = i;
            oursLines.clear();
            theirsLines.clear();
            const int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
            labelOurs = (spaceIdx >= 0) ? trimmed.mid(spaceIdx + 1).trimmed()
                                        : QStringLiteral("HEAD");
        } else if (trimmed == QStringLiteral("=======") && state == InOurs) {
            state = InTheirs;
        } else if (trimmed.startsWith(QStringLiteral(">>>>>>>")) && state == InTheirs) {
            const int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
            labelTheirs = (spaceIdx >= 0) ? trimmed.mid(spaceIdx + 1).trimmed()
                                          : QStringLiteral("MERGE_HEAD");

            ConflictBlock block;
            block.index = blockIndex++;
            block.startLine = startLine + 1;
            block.endLine = i + 1;
            block.labelOurs = labelOurs;
            block.labelTheirs = labelTheirs;
            block.oursContent = oursLines.join(QStringLiteral("\n"));
            block.theirsContent = theirsLines.join(QStringLiteral("\n"));
            blocks.append(block);
            state = Normal;
        } else if (state == InOurs) {
            oursLines.append(lines[i]);
        } else if (state == InTheirs) {
            theirsLines.append(lines[i]);
        }
    }
    return blocks;
}

// ═══════════════════════════════════════════════════════════════════
//  ConflictResolver
// ═══════════════════════════════════════════════════════════════════

QVector<ConflictFile> ConflictResolver::detectConflicts(const QString &repoPath,
                                                          QString *error)
{
    QVector<ConflictFile> result;

    QStringList conflictPaths;
    const GitService::Result listResult = GitService::getConflictFiles(
        repoPath, &conflictPaths, error);
    if (!listResult.success || conflictPaths.isEmpty()) {
        return result;
    }

    for (const QString &filePath : conflictPaths) {
        ConflictFile cf;
        cf.filePath = filePath;

        const GitService::ConflictVersions versions =
            GitService::getConflictVersions(repoPath, filePath);
        cf.baseContent = versions.base;
        cf.oursContent = versions.ours;
        cf.theirsContent = versions.theirs;

        const QString fullPath = repoPath + QStringLiteral("/") + filePath;
        QFile file(fullPath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            cf.fullContent = QString::fromUtf8(file.readAll());
            file.close();
        }

        cf.blocks = ConflictResolver::parseConflictMarkers(cf.fullContent);
        if (!cf.blocks.isEmpty()) {
            result.append(cf);
        }
    }
    return result;
}

QString ConflictResolver::buildAIRequest(const QVector<ConflictFile> &files,
                                           const QString &userIntent)
{
    QString prompt;
    prompt += QStringLiteral(
        "你是一个代码合并冲突调解助手。\n\n"
        "对于每个冲突块，你需要分析两边的代码差异，结合用户意图，给出最优合并方案。\n"
        "必须返回严格的 JSON 数组（不要在 JSON 外输出任何文字）：\n\n"
        "[\n"
        "  {\n"
        "    \"file\": \"src/main.cpp\",\n"
        "    \"blockIndex\": 0,\n"
        "    \"resolvedCode\": \"合并后的完整代码\",\n"
        "    \"reason\": \"为什么这样合并\"\n"
        "  },\n"
        "  ...\n"
        "]\n\n");

    prompt += QStringLiteral("## 用户意图\n%1\n\n").arg(userIntent);

    prompt += QStringLiteral("## 冲突分析\n\n");

    for (const ConflictFile &file : files) {
        prompt += QStringLiteral("### 文件：%1（%2 处冲突）\n\n")
                      .arg(file.filePath)
                      .arg(file.blocks.size());

        for (const ConflictBlock &block : file.blocks) {
            prompt += QStringLiteral("**冲突 #%1**（行 %2-%3）：\n")
                          .arg(block.index + 1)
                          .arg(block.startLine)
                          .arg(block.endLine);
            prompt += QStringLiteral("```diff\n");
            prompt += QStringLiteral("<<<<<<< %1\n").arg(block.labelOurs);
            prompt += block.oursContent + QLatin1Char('\n');
            prompt += QStringLiteral("=======\n");
            prompt += block.theirsContent + QLatin1Char('\n');
            prompt += QStringLiteral(">>>>>>> %1\n").arg(block.labelTheirs);
            prompt += QStringLiteral("```\n\n");
        }
    }

    prompt += QStringLiteral("现在请为每个冲突块输出 JSON 解决方案：");
    return prompt;
}

QVector<ConflictResolution> ConflictResolver::parseAIResponse(
    const QString &jsonResponse, const QVector<ConflictFile> &files)
{
    QVector<ConflictResolution> resolutions;

    int bracketStart = jsonResponse.indexOf(QLatin1Char('['));
    int bracketEnd = jsonResponse.lastIndexOf(QLatin1Char(']'));
    if (bracketStart < 0 || bracketEnd <= bracketStart) {
        return resolutions;
    }

    const QString jsonText = jsonResponse.mid(bracketStart, bracketEnd - bracketStart + 1);
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        return resolutions;
    }

    // 构建 filePath→ConflictFile 快速映射
    QMap<QString, const ConflictFile *> fileMap;
    for (const ConflictFile &f : files) {
        fileMap[f.filePath] = &f;
    }

    const QJsonArray arr = doc.array();
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) continue;
        const QJsonObject obj = val.toObject();
        const QString filePath = obj[QStringLiteral("file")].toString();
        const int blockIndex = obj[QStringLiteral("blockIndex")].toInt(-1);
        const QString resolvedCode = obj[QStringLiteral("resolvedCode")].toString();
        const QString reason = obj[QStringLiteral("reason")].toString();

        if (filePath.isEmpty() || blockIndex < 0 || resolvedCode.isEmpty()) {
            continue;
        }

        // 验证 filePath + blockIndex 是否有效
        const ConflictFile *cf = fileMap.value(filePath, nullptr);
        if (cf == nullptr) continue;
        if (blockIndex >= cf->blocks.size()) continue;

        ConflictResolution res;
        res.filePath = filePath;
        res.blockIndex = blockIndex;
        res.resolvedCode = resolvedCode;
        res.reason = reason;
        resolutions.append(res);
    }

    return resolutions;
}

QString ConflictResolver::applyResolutions(const ConflictFile &file,
                                             const QVector<ConflictResolution> &accepted)
{
    QMap<int, QString> replaceMap;
    for (const ConflictResolution &r : accepted) {
        if (r.accepted && r.filePath == file.filePath) {
            replaceMap[r.blockIndex] = r.resolvedCode;
        }
    }
    if (replaceMap.isEmpty()) {
        return file.fullContent;
    }

    const QStringList lines = file.fullContent.split(QStringLiteral("\n"));
    QStringList result;
    int blockIdx = 0;

    for (int i = 0; i < lines.size(); ) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed.startsWith(QStringLiteral("<<<<<<<"))) {
            int endLine = i;
            for (int j = i; j < lines.size(); ++j) {
                if (lines[j].trimmed().startsWith(QStringLiteral(">>>>>>>"))) {
                    endLine = j;
                    break;
                }
            }
            if (replaceMap.contains(blockIdx)) {
                result.append(replaceMap[blockIdx].split(QStringLiteral("\n")));
            } else {
                for (int j = i; j <= endLine; ++j) {
                    result.append(lines[j]);
                }
            }
            i = endLine + 1;
            ++blockIdx;
        } else {
            result.append(lines[i]);
            ++i;
        }
    }
    return result.join(QStringLiteral("\n"));
}
