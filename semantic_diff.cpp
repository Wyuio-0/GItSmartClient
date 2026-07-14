#include "semantic_diff.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

QString SemanticDiff::buildPrompt(const QString &filePath,
                                   const QString &diffContent)
{
    return QStringLiteral(
        "你是一个资深代码审查专家。请对以下代码变更进行**语义级分析**（意图级），"
        "而不是逐行描述 diff。\n\n"
        "文件：%1\n\n"
        "Git Diff：\n```diff\n%2\n```\n\n"
        "请以 JSON 格式返回分析结果（只返回 JSON，不要 markdown 包裹）：\n"
        "{\n"
        "  \"summary\": \"一句话总结这次改动的核心意图（中文，不超过50字）\",\n"
        "  \"intentAnalysis\": \"详细意图分析：这段代码做了什么、为什么这样做、"
                            "解决了什么问题（中文，2-4句）\",\n"
        "  \"keyChanges\": [\"关键变更点1\", \"关键变更点2\"],\n"
        "  \"impactAssessment\": \"影响评估：这个改动会影响哪些下游模块或调用方、"
                                "可能引入什么风险\",\n"
        "  \"suggestions\": [\"具体可操作的 Code Review 建议1\", \"建议2\"]\n"
        "}\n\n"
        "规则：\n"
        "1. 关注「为什么改」而非「改了什么行」—— 这是语义 diff 的核心价值\n"
        "2. 如果发现潜在风险（空指针、边界条件、线程安全、资源泄漏等），"
           "在 impactAssessment 中明确指出\n"
        "3. suggestions 给出具体可操作的 Code Review 建议，每条建议要具体到逻辑层面\n"
        "4. 如果 diff 是新增文件，分析其设计意图和架构定位\n"
        "5. 如果 diff 涉及 API 变更（函数签名、返回值类型等），"
           "务必评估对调用方的影响\n"
        "6. 如果 diff 修改了算法或数据结构，评估性能和行为变化\n"
        "7. 即使 diff 很小（<5行），也要认真分析其语义影响 —— "
           "小改动可能有大影响\n"
    ).arg(filePath, diffContent);
}

SemanticDiffResult SemanticDiff::parseResponse(const QString &jsonResponse)
{
    SemanticDiffResult result;
    result.rawResponse = jsonResponse;

    QString json = jsonResponse.trimmed();
    if (json.isEmpty()) {
        return result;
    }

    // 去除 markdown 代码块包裹
    static const QRegularExpression mdRegex(
        QStringLiteral("```(?:json)?\\s*\\n?([\\s\\S]*?)\\n?```"));
    const QRegularExpressionMatch match = mdRegex.match(json);
    if (match.hasMatch()) {
        json = match.captured(1).trimmed();
    }

    // 尝试找到第一个 { 到最后一个 } 之间的内容
    const int braceStart = json.indexOf(QLatin1Char('{'));
    const int braceEnd = json.lastIndexOf(QLatin1Char('}'));
    if (braceStart >= 0 && braceEnd > braceStart) {
        json = json.mid(braceStart, braceEnd - braceStart + 1);
    }

    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) {
        return result;
    }

    const QJsonObject obj = doc.object();
    result.summary = obj.value(QStringLiteral("summary")).toString().trimmed();
    result.intentAnalysis = obj.value(QStringLiteral("intentAnalysis")).toString().trimmed();
    result.impactAssessment = obj.value(QStringLiteral("impactAssessment")).toString().trimmed();

    const QJsonArray changes = obj.value(QStringLiteral("keyChanges")).toArray();
    for (const auto &c : changes) {
        const QString s = c.toString().trimmed();
        if (!s.isEmpty()) {
            result.keyChanges.append(s);
        }
    }

    const QJsonArray suggestions = obj.value(QStringLiteral("suggestions")).toArray();
    for (const auto &s : suggestions) {
        const QString str = s.toString().trimmed();
        if (!str.isEmpty()) {
            result.suggestions.append(str);
        }
    }

    result.success = !result.summary.isEmpty() || !result.intentAnalysis.isEmpty();
    return result;
}
