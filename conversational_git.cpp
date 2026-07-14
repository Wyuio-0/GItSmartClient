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
        // 重要：明确告诉 AI 远程跟踪分支有哪些，避免 AI 自己编造不存在的远程分支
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

    // 最近提交（最多 10 条）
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
//  构造 AI Prompt
// ═══════════════════════════════════════════════════════════════

QString ConversationalGit::buildAIPrompt(const QString &repoPath,
                                          const QString &userIntent)
{
    const QString context = gatherGitContext(repoPath);

    return QStringLiteral(
        "你是一个 Git 智能终端助手，运行在用户的 Git GUI 客户端中。\n"
        "用户会用自然语言描述想做的事情。你需要理解意图，然后返回一个 JSON 执行计划。\n\n"
        "%1\n"
        "---\n"
        "用户说：「%2」\n\n"
        "请返回一个 JSON 对象（不要带 markdown 代码块标记）：\n"
        "{\n"
        "  \"understood\": true,\n"
        "  \"needsClarification\": false,\n"
        "  \"clarificationQuestion\": \"\",\n"
        "  \"explanation\": \"用中文简述你理解了用户要做什么\",\n"
        "  \"steps\": [\n"
        "    {\n"
        "      \"command\": \"git\",\n"
        "      \"args\": [\"具体的\", \"git\", \"子命令和参数\"],\n"
        "      \"description\": \"这一步用中文描述在做什么\",\n"
        "      \"destructive\": false\n"
        "    }\n"
        "  ]\n"
        "}\n\n"
        "规则：\n"
        "1. 如果用户意图明确，设置 understood=true 并给出 steps。\n"
        "2. 如果用户意图模糊（比如\"帮我搞一下分支\"这种），设置 needsClarification=true，在 clarificationQuestion 里用中文追问一个具体问题。\n"
        "3. 每个 step 的 description 用中文，让用户能看懂你要执行什么命令。\n"
        "4. destructive 字段：git reset --hard、git push --force、git branch -D、git clean -f 等不可逆操作为 true，其余为 false。\n"
        "5. 如果需要 cherry-pick，先在 description 中写明要挑哪些 commit，args 中填具体的 hash。\n"
        "6. 不要生成教学性质的纯查询（如\"去读 Pro Git 第3章\"），只生成可直接执行的 Git 操作。\n"
        "7. 禁止使用 git commit --allow-empty、git rebase --onto 等复杂变基操作，除非用户明确要求。\n"
        "8. 如果用户的请求不需要执行任何 Git 命令（比如纯咨询），返回 steps 为空数组，在 explanation 中直接作答。\n"
        "9. 只返回 JSON，不要有任何其他文字。\n"
        "\n"
        "⚠ 上游/推送相关强制规则：\n"
        "10. 设置上游（--set-upstream-to）前，必须确认目标远程分支存在于「远程跟踪分支」列表中。\n"
        "    如果远程跟踪分支不存在，不能用 --set-upstream-to，需要改为 push -u origin <分支名>（推送并同时设置上游）。\n"
        "11. 如果用户要求\"建立上游\"但没有指定远程名，默认使用 origin；如果 origin 也不存在，追问用户。\n"
        "12. 推送到新分支时，用 push -u origin <分支名> 一步完成（-u 会同时设置上游），禁止拆成 push + set-upstream 两步。\n"
        "13. 绝对不要自己编造不存在的分支名或远程分支名。只能使用上下文信息中明确列出的分支。\n"
        "14. 如果用户请求涉及的分支或远程在上下文中不存在，设置 needsClarification=true 并追问清楚。")
        .arg(context, userIntent);
}

// ═══════════════════════════════════════════════════════════════
//  解析 AI 返回
// ═══════════════════════════════════════════════════════════════

AIGitPlan ConversationalGit::parseAIResponse(const QString &jsonResponse)
{
    AIGitPlan plan;
    plan.rawJson = jsonResponse;

    // 尝试提取 JSON（AI 有时会在 JSON 外包裹 markdown 代码块）
    QString json = jsonResponse.trimmed();

    // 去掉 ```json ... ``` 包裹
    static const QRegularExpression mdBlock(QStringLiteral("```(?:json)?\\s*([\\s\\S]*?)```"));
    QRegularExpressionMatch match = mdBlock.match(json);
    if (match.hasMatch()) {
        json = match.captured(1).trimmed();
    }

    // 找到第一个 { 到最后一个 }
    int braceStart = json.indexOf(QLatin1Char('{'));
    int braceEnd = json.lastIndexOf(QLatin1Char('}'));
    if (braceStart < 0 || braceEnd <= braceStart) {
        return plan; // 不是 JSON
    }
    json = json.mid(braceStart, braceEnd - braceStart + 1);

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (doc.isNull() || !doc.isObject()) {
        return plan;
    }

    QJsonObject root = doc.object();
    plan.understood = root.value(QStringLiteral("understood")).toBool(false);
    plan.needsClarification = root.value(QStringLiteral("needsClarification")).toBool(false);
    plan.clarificationQuestion = root.value(QStringLiteral("clarificationQuestion")).toString();
    plan.explanation = root.value(QStringLiteral("explanation")).toString();

    QJsonArray stepsArr = root.value(QStringLiteral("steps")).toArray();
    for (const QJsonValue &stepVal : stepsArr) {
        if (!stepVal.isObject()) continue;
        QJsonObject stepObj = stepVal.toObject();

        GitStep step;
        step.command = stepObj.value(QStringLiteral("command")).toString(QStringLiteral("git"));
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
