#include "conversational_git.h"
#include "gitservice.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

// ═══════════════════════════════════════════════════════════════
//  收集 Git 仓库上下文
// ═══════════════════════════════════════════════════════════════

QString ConversationalGit::gatherGitContext(const QString &repoPath)
{
    QString ctx;
    ctx += QStringLiteral("=== 当前仓库状态 ===\n");

    // 当前分支
    const QString branch = GitService::getCurrentBranch(repoPath);
    ctx += QStringLiteral("当前分支: %1\n").arg(branch.isEmpty() ? QStringLiteral("(不在任何分支上)") : branch);

    // 上游
    const QString upstream = GitService::getCurrentUpstream(repoPath);
    ctx += QStringLiteral("上游跟踪: %1\n").arg(upstream.isEmpty() ? QStringLiteral("(无)") : upstream);

    // 本地分支列表
    QVector<GitService::BranchInfo> branches;
    QString errorHint;
    GitService::Result r = GitService::listBranches(repoPath, &branches, &errorHint);
    if (r.success) {
        QStringList localNames;
        QStringList remoteNames;
        for (const auto &b : branches) {
            if (b.isRemote) {
                remoteNames.append(b.name);
            } else {
                localNames.append(b.name);
            }
        }
        ctx += QStringLiteral("本地分支: %1\n").arg(localNames.isEmpty() ? QStringLiteral("(无)") : localNames.join(QStringLiteral(", ")));
        ctx += QStringLiteral("远程跟踪分支: %1\n").arg(remoteNames.isEmpty() ? QStringLiteral("(无)") : remoteNames.join(QStringLiteral(", ")));
        ctx += QStringLiteral("（注意：不存在于上述列表中的远程分支不可用于 --set-upstream-to，必须先 push）\n");
    }

    // 远端仓库
    QVector<GitService::RemoteInfo> remotes;
    r = GitService::listRemotes(repoPath, &remotes, &errorHint);
    if (r.success && !remotes.isEmpty()) {
        for (const auto &rm : remotes) {
            ctx += QStringLiteral("远端 %1: %2\n").arg(rm.name, rm.fetchUrl);
        }
    } else {
        ctx += QStringLiteral("远端: (无)\n");
    }

    // 最近提交
    QVector<GitService::CommitInfo> commits;
    r = GitService::getCommitLog(repoPath, &commits, 10, &errorHint, false);
    if (r.success && !commits.isEmpty()) {
        ctx += QStringLiteral("\n=== 最近提交 ===\n");
        for (const auto &c : commits) {
            ctx += QStringLiteral("%1  %2  (%3, %4)\n")
                       .arg(c.shortHash, c.message, c.author, c.relativeDate);
        }
    }

    // 工作区状态
    QVector<GitService::FileStatus> statuses;
    r = GitService::readFileStatus(repoPath, &statuses, &errorHint);
    if (r.success) {
        int modified = 0, untracked = 0, staged = 0;
        for (const auto &s : statuses) {
            if (s.xStatus == QLatin1Char('?') && s.yStatus == QLatin1Char('?')) {
                ++untracked;
            } else if (!s.xStatus.isSpace() || !s.yStatus.isSpace()) {
                ++modified;
                if (!s.xStatus.isSpace() && s.xStatus != QLatin1Char('?')) {
                    ++staged;
                }
            }
        }
        QStringList parts;
        if (modified > 0) parts.append(QStringLiteral("已修改 %1 个").arg(modified));
        if (staged > 0) parts.append(QStringLiteral("已暂存 %1 个").arg(staged));
        if (untracked > 0) parts.append(QStringLiteral("未跟踪 %1 个").arg(untracked));
        ctx += QStringLiteral("\n=== 工作区状态 ===\n");
        ctx += parts.isEmpty() ? QStringLiteral("工作区干净\n") : parts.join(QStringLiteral("，")) + QStringLiteral("\n");
    }

    return ctx;
}

// ═══════════════════════════════════════════════════════════════
//  构造 AI Prompt（无历史，向后兼容）
// ═══════════════════════════════════════════════════════════════

QString ConversationalGit::buildAIPrompt(const QString &repoPath,
                                          const QString &userIntent)
{
    return buildAIPrompt(repoPath, userIntent, QStringList());
}

// ═══════════════════════════════════════════════════════════════
//  构造 AI Prompt（带对话历史）
// ═══════════════════════════════════════════════════════════════

QString ConversationalGit::buildAIPrompt(const QString &repoPath,
                                          const QString &userIntent,
                                          const QStringList &chatHistory)
{
    const QString context = gatherGitContext(repoPath);

    QString prompt;
    prompt += QStringLiteral(
        "你是一个 AI 编程助手，内嵌在用户的 Git GUI 客户端中。你是用户的编程伙伴，"
        "不是命令行工具。\n\n"
        "## 最重要的规则\n\n"
        "**默认情况（99% 的对话）：直接用自然语言回复。**\n"
        "像正常聊天一样 —— 你可以闲聊、解释概念、讨论代码设计、讲笑话、"
        "回答任何编程问题。不要输出 JSON，不要用格式化的结构，就是正常的对话。\n\n"
        "**唯一例外：当且仅当用户明确要求你执行 Git 操作时**\n"
        "（比如「帮我合并」「推送一下」「创建一个分支叫 xxx」），"
        "在自然语言回复的末尾，附加一个 JSON 代码块：\n\n"
        "```gitplan\n"
        "{\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"merge\", \"main\"], "
        "\"description\": \"合并 main 分支到当前分支\", \"destructive\": false}\n"
        "  ]\n"
        "}\n"
        "```\n\n"
        "JSON 字段说明：\n"
        "- steps: 要执行的 git 命令列表，按顺序执行\n"
        "- args: git 子命令和参数（不含 \"git\" 本身），如 [\"log\", \"--oneline\", \"-5\"]\n"
        "- description: 中文描述这一步在做什么\n"
        "- destructive: 不可逆操作（reset --hard、push --force、branch -D、clean -f）为 true\n\n"
        "Git 操作硬规则：\n"
        "- **Push 前必须先 pull：** 任何 push 操作都要拆成两步 — 先 git pull --rebase，成功后再 git push。\n"
        "  不要单独发 push！远端可能有别人推送的新提交，直接 push 会被拒绝。\n"
        "- 设置上游前确认远程跟踪分支在上下文里存在，不存在就用 push -u\n"
        "- 禁止编造不存在的分支名\n"
        "- 信息不足时就问（如不知道推送到哪个远端）"
    );

    // 对话历史
    if (!chatHistory.isEmpty()) {
        prompt += QStringLiteral("\n## 对话历史\n");
        int recent = qMax(0, chatHistory.size() - 10);
        for (int i = recent; i < chatHistory.size(); ++i) {
            prompt += chatHistory[i] + QStringLiteral("\n");
        }
    }

    // Git 上下文
    prompt += QStringLiteral("\n## Git 仓库状态\n%1\n").arg(context);

    // 用户输入
    prompt += QStringLiteral("\n## 用户输入\n%1\n").arg(userIntent);
    return prompt;
}

// ═══════════════════════════════════════════════════════════════
//  解析 AI 返回
// ═══════════════════════════════════════════════════════════════

AIGitPlan ConversationalGit::parseAIResponse(const QString &jsonResponse)
{
    AIGitPlan plan;
    plan.rawJson = jsonResponse;
    plan.understood = true;

    // ── 1. 提取 ```gitplan ... ``` 块 ──
    static const QRegularExpression gitplanRe(
        QStringLiteral("```gitplan\\s*([\\s\\S]*?)```"));
    const QRegularExpressionMatch gpMatch = gitplanRe.match(jsonResponse);
    if (gpMatch.hasMatch()) {
        // 有 git 操作计划
        const QString json = gpMatch.captured(1).trimmed();

        QJsonParseError parseError;
        QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parseError);
        if (!doc.isNull() && doc.isObject()) {
            QJsonObject root = doc.object();
            QJsonArray stepsArr = root.value(QStringLiteral("steps")).toArray();
            for (const QJsonValue &stepVal : stepsArr) {
                if (!stepVal.isObject()) continue;
                QJsonObject stepObj = stepVal.toObject();

                GitStep step;
                step.command = stepObj.value(QStringLiteral("command"))
                                   .toString(QStringLiteral("git"));
                QJsonArray argsArr = stepObj.value(QStringLiteral("args")).toArray();
                for (const QJsonValue &argVal : argsArr) {
                    step.args.append(argVal.toString());
                }
                step.description = stepObj.value(QStringLiteral("description")).toString();
                step.destructive = stepObj.value(QStringLiteral("destructive")).toBool(false);
                plan.steps.append(step);
            }
        }

        // 去掉 gitplan 块后的剩余文本作为对话消息
        QString chatText = jsonResponse;
        chatText.remove(gpMatch.capturedStart(), gpMatch.capturedLength());
        plan.chatMessage = chatText.trimmed();
        return plan;
    }

    // ── 2. 兼容旧格式：纯 JSON（整个响应就是 JSON） ──
    QString json = jsonResponse.trimmed();
    // 去掉 ```json ... ``` 包裹
    static const QRegularExpression mdBlock(QStringLiteral("```(?:json)?\\s*([\\s\\S]*?)```"));
    QRegularExpressionMatch match = mdBlock.match(json);
    if (match.hasMatch()) {
        json = match.captured(1).trimmed();
    }
    int braceStart = json.indexOf(QLatin1Char('{'));
    int braceEnd = json.lastIndexOf(QLatin1Char('}'));
    if (braceStart >= 0 && braceEnd > braceStart) {
        json = json.mid(braceStart, braceEnd - braceStart + 1);
        QJsonParseError parseError;
        QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parseError);
        if (!doc.isNull() && doc.isObject()) {
            QJsonObject root = doc.object();
            plan.chatMessage = root.value(QStringLiteral("message")).toString();
            plan.explanation = root.value(QStringLiteral("explanation")).toString();
            plan.needsClarification = root.value(
                QStringLiteral("needsClarification")).toBool(false);
            plan.clarificationQuestion = root.value(
                QStringLiteral("clarificationQuestion")).toString();

            QJsonArray stepsArr = root.value(QStringLiteral("steps")).toArray();
            for (const QJsonValue &stepVal : stepsArr) {
                if (!stepVal.isObject()) continue;
                QJsonObject stepObj = stepVal.toObject();
                GitStep step;
                step.command = stepObj.value(QStringLiteral("command"))
                                   .toString(QStringLiteral("git"));
                QJsonArray argsArr = stepObj.value(QStringLiteral("args")).toArray();
                for (const QJsonValue &argVal : argsArr) {
                    step.args.append(argVal.toString());
                }
                step.description = stepObj.value(QStringLiteral("description")).toString();
                step.destructive = stepObj.value(QStringLiteral("destructive")).toBool(false);
                plan.steps.append(step);
            }
            return plan;
        }
    }

    // ── 3. 纯文本 → 当作对话消息 ──
    plan.chatMessage = jsonResponse.trimmed();
    return plan;
}
