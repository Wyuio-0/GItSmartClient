#ifndef SEMANTIC_DIFF_H
#define SEMANTIC_DIFF_H

#include <QString>
#include <QStringList>

/// AI 语义 Diff 分析结果
struct SemanticDiffResult {
    QString summary;              // 一句话总结：这次改动的核心意图
    QString intentAnalysis;       // 详细意图分析
    QStringList keyChanges;       // 关键变更点列表
    QString impactAssessment;     // 影响评估
    QStringList suggestions;      // Code Review 建议
    bool success = false;
    QString rawResponse;          // 原始 AI 响应（调试用）
};

class SemanticDiff
{
public:
    /// 构造发送给 AI 的语义分析 prompt
    static QString buildPrompt(const QString &filePath,
                               const QString &diffContent);

    /// 解析 AI 返回的 JSON，提取语义分析结果
    static SemanticDiffResult parseResponse(const QString &jsonResponse);
};

#endif // SEMANTIC_DIFF_H
