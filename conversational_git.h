#ifndef CONVERSATIONAL_GIT_H
#define CONVERSATIONAL_GIT_H

#include <QString>
#include <QStringList>
#include <QVector>

/// 单步 Git 操作
struct GitStep {
    QString command;        // "git"
    QStringList args;       // ["log", "--oneline", ...]
    QString description;    // 人类可读的描述（中文）
    bool destructive;       // 是否需要二次确认
};

/// AI 返回的解析结果
struct AIGitPlan {
    bool understood = false;
    bool needsClarification = false;
    QString clarificationQuestion;
    QString chatMessage;            // AI 的对话回复（非 git 操作时使用）
    QString explanation;            // 有 git 操作时，AI 复述用户意图
    QVector<GitStep> steps;
    QString rawJson;                // 原始 JSON（调试用）
};

class ConversationalGit
{
public:
    /// 收集当前仓库的上下文信息，供 AI 理解当前状态。
    static QString gatherGitContext(const QString &repoPath);

    /// 构造发送给 AI 的完整 prompt（无历史）。
    static QString buildAIPrompt(const QString &repoPath,
                                 const QString &userIntent);

    /// 构造发送给 AI 的完整 prompt（带对话历史）。
    static QString buildAIPrompt(const QString &repoPath,
                                 const QString &userIntent,
                                 const QStringList &chatHistory);

    /// 解析 AI 返回的 JSON，提取执行计划。
    static AIGitPlan parseAIResponse(const QString &jsonResponse);
};

#endif // CONVERSATIONAL_GIT_H
