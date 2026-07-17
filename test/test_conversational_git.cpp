#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>

#include "conversational_git.h"

class TestConversationalGit : public QObject
{
    Q_OBJECT

private slots:
    // ── parseAIResponse: 旧 JSON 格式 ──
    void testParseAIResponse_validJson();

    // ── parseAIResponse: 新 gitplan 格式 ──
    void testParseAIResponse_gitplanFormat();
    void testParseAIResponse_gitplanWithChatText();
    void testParseAIResponse_gitplanMultipleSteps();
    void testParseAIResponse_gitplanDestructiveStep();

    // ── parseAIResponse: 纯文本 ──
    void testParseAIResponse_pureText();
    void testParseAIResponse_emptyInput();

    // ── parseAIResponse: 旧 JSON 边缘情况 ──
    void testParseAIResponse_needsClarification();
    void testParseAIResponse_jsonWithMarkdownBlock();
    void testParseAIResponse_malformedJson();

    // ── buildAIPrompt ──
    void testBuildAIPrompt_containsUserIntent();
    void testBuildAIPrompt_withChatHistory();
};

// ═══════════════════════════════════════════════════════════════════
//  parseAIResponse: 旧 JSON 格式（兼容路径）
// ═══════════════════════════════════════════════════════════════════

void TestConversationalGit::testParseAIResponse_validJson()
{
    const QString input = QStringLiteral(
        "{"
        "  \"understood\": true,"
        "  \"needsClarification\": false,"
        "  \"clarificationQuestion\": \"\","
        "  \"explanation\": \"将当前修改暂存并提交\","
        "  \"steps\": ["
        "    {"
        "      \"command\": \"git\","
        "      \"args\": [\"add\", \".\"],"
        "      \"description\": \"暂存所有改动\","
        "      \"destructive\": false"
        "    },"
        "    {"
        "      \"command\": \"git\","
        "      \"args\": [\"commit\", \"-m\", \"feat: init\"],"
        "      \"description\": \"提交暂存区\","
        "      \"destructive\": false"
        "    }"
        "  ]"
        "}"
    );

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QVERIFY(plan.understood);
    QVERIFY(!plan.needsClarification);
    QVERIFY(plan.clarificationQuestion.isEmpty());
    QCOMPARE(plan.explanation, QStringLiteral("将当前修改暂存并提交"));
    QCOMPARE(plan.steps.size(), 2);
    // 第一步：git add .
    QCOMPARE(plan.steps[0].command, QStringLiteral("git"));
    QCOMPARE(plan.steps[0].args.size(), 2);
    QCOMPARE(plan.steps[0].args[0], QStringLiteral("add"));
    QCOMPARE(plan.steps[0].args[1], QStringLiteral("."));
    QVERIFY(!plan.steps[0].destructive);
    // 第二步：git commit
    QCOMPARE(plan.steps[1].args[0], QStringLiteral("commit"));
    QCOMPARE(plan.steps[1].description, QStringLiteral("提交暂存区"));
    // rawJson 原样保留
    QVERIFY(!plan.rawJson.isEmpty());
    QVERIFY(plan.rawJson.contains(QStringLiteral("feat: init")));
}

// ═══════════════════════════════════════════════════════════════════
//  parseAIResponse: gitplan 格式
// ═══════════════════════════════════════════════════════════════════

void TestConversationalGit::testParseAIResponse_gitplanFormat()
{
    const QString input = QStringLiteral(
        "好的，我来帮你创建新分支并切换过去。\n\n"
        "```gitplan\n"
        "{\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"checkout\", \"-b\", \"feature-login\"], "
        "\"description\": \"创建并切换到 feature-login 分支\", \"destructive\": false}\n"
        "  ]\n"
        "}\n"
        "```");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    // 有 gitplan 块 → steps 应被解析
    QCOMPARE(plan.steps.size(), 1);
    QCOMPARE(plan.steps[0].command, QStringLiteral("git"));
    QCOMPARE(plan.steps[0].args.size(), 3);
    QCOMPARE(plan.steps[0].args[0], QStringLiteral("checkout"));
    QCOMPARE(plan.steps[0].args[1], QStringLiteral("-b"));
    QCOMPARE(plan.steps[0].args[2], QStringLiteral("feature-login"));
    QVERIFY(!plan.steps[0].destructive);
    // chatMessage 应包含 gitplan 块之外的文本
    QVERIFY(plan.chatMessage.contains(QStringLiteral("好的，我来帮你创建新分支")));
    QVERIFY(!plan.chatMessage.contains(QStringLiteral("gitplan")));
}

void TestConversationalGit::testParseAIResponse_gitplanWithChatText()
{
    // gitplan 块前后都有对话文本
    const QString input = QStringLiteral(
        "我理解了你的需求。\n\n"
        "```gitplan\n"
        "{\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"merge\", \"main\"], "
        "\"description\": \"合并 main 到当前分支\", \"destructive\": false}\n"
        "  ]\n"
        "}\n"
        "```\n\n"
        "合并完成后记得检查是否有冲突。");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QCOMPARE(plan.steps.size(), 1);
    QCOMPARE(plan.steps[0].args[0], QStringLiteral("merge"));
    // chatMessage 应包含去掉 gitplan 块后的全部文本
    QVERIFY(plan.chatMessage.contains(QStringLiteral("我理解了你的需求")));
    QVERIFY(plan.chatMessage.contains(QStringLiteral("合并完成后记得检查是否有冲突")));
    // 不应包含 gitplan 块
    QVERIFY(!plan.chatMessage.contains(QStringLiteral("gitplan")));
    QVERIFY(!plan.chatMessage.contains(QStringLiteral("```")));
}

void TestConversationalGit::testParseAIResponse_gitplanMultipleSteps()
{
    const QString input = QStringLiteral(
        "好的，先拉取再推送。\n\n"
        "```gitplan\n"
        "{\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"pull\", \"--rebase\"], "
        "\"description\": \"拉取远端更新并变基\", \"destructive\": false},\n"
        "    {\"command\": \"git\", \"args\": [\"push\"], "
        "\"description\": \"推送到远端\", \"destructive\": false},\n"
        "    {\"command\": \"git\", \"args\": [\"log\", \"--oneline\", \"-3\"], "
        "\"description\": \"查看最近 3 条提交\", \"destructive\": false}\n"
        "  ]\n"
        "}\n"
        "```");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QCOMPARE(plan.steps.size(), 3);
    QCOMPARE(plan.steps[0].args[0], QStringLiteral("pull"));
    QCOMPARE(plan.steps[1].args[0], QStringLiteral("push"));
    QCOMPARE(plan.steps[2].args[0], QStringLiteral("log"));
    QCOMPARE(plan.steps[2].args.size(), 3);  // log --oneline -3
}

void TestConversationalGit::testParseAIResponse_gitplanDestructiveStep()
{
    const QString input = QStringLiteral(
        "```gitplan\n"
        "{\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"reset\", \"--hard\", \"HEAD~1\"], "
        "\"description\": \"回退到上一个提交\", \"destructive\": true}\n"
        "  ]\n"
        "}\n"
        "```");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QCOMPARE(plan.steps.size(), 1);
    QCOMPARE(plan.steps[0].command, QStringLiteral("git"));
    QVERIFY(plan.steps[0].destructive);
    QCOMPARE(plan.steps[0].args[0], QStringLiteral("reset"));
}

// ═══════════════════════════════════════════════════════════════════
//  parseAIResponse: 纯文本
// ═══════════════════════════════════════════════════════════════════

void TestConversationalGit::testParseAIResponse_pureText()
{
    // 无 gitplan、无 JSON → 整个响应作为 chatMessage
    const QString input = QStringLiteral(
        "你好！我是 AI 编程助手，有什么可以帮助你的吗？\n"
        "你可以问我任何编程相关的问题。");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QVERIFY(plan.understood);  // 默认 true
    QCOMPARE(plan.steps.size(), 0);
    QCOMPARE(plan.chatMessage, input.trimmed());
    // rawJson 应保留原始输入
    QCOMPARE(plan.rawJson, input);
}

void TestConversationalGit::testParseAIResponse_emptyInput()
{
    const AIGitPlan plan = ConversationalGit::parseAIResponse(QString());

    QVERIFY(plan.understood);
    QCOMPARE(plan.steps.size(), 0);
    QVERIFY(plan.chatMessage.isEmpty());
    QVERIFY(plan.rawJson.isEmpty());
}

// ═══════════════════════════════════════════════════════════════════
//  parseAIResponse: 旧 JSON 边缘情况
// ═══════════════════════════════════════════════════════════════════

void TestConversationalGit::testParseAIResponse_needsClarification()
{
    const QString input = QStringLiteral(
        "{"
        "  \"understood\": false,"
        "  \"needsClarification\": true,"
        "  \"clarificationQuestion\": \"你想合并到哪个分支？main 还是 develop？\","
        "  \"explanation\": \"\","
        "  \"steps\": []"
        "}");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    // parseAIResponse 总是将 understood 设为 true（AI 理解到了只是需要更多信息）
    QVERIFY(plan.understood);
    QVERIFY(plan.needsClarification);
    QCOMPARE(plan.clarificationQuestion,
             QStringLiteral("你想合并到哪个分支？main 还是 develop？"));
    QCOMPARE(plan.steps.size(), 0);
}

void TestConversationalGit::testParseAIResponse_jsonWithMarkdownBlock()
{
    // 旧格式但被 ```json ... ``` 包裹
    const QString input = QStringLiteral(
        "```json\n"
        "{\n"
        "  \"message\": \"操作完成\",\n"
        "  \"explanation\": \"已成功提交所有更改\",\n"
        "  \"steps\": [\n"
        "    {\"command\": \"git\", \"args\": [\"status\"], "
        "\"description\": \"查看状态\"}\n"
        "  ]\n"
        "}\n"
        "```");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    QCOMPARE(plan.steps.size(), 1);
    QCOMPARE(plan.explanation, QStringLiteral("已成功提交所有更改"));
    QCOMPARE(plan.chatMessage, QStringLiteral("操作完成"));
}

void TestConversationalGit::testParseAIResponse_malformedJson()
{
    // 看起来像 JSON 但不是合法 JSON → 应 fallback 为纯文本
    const QString input = QStringLiteral(
        "{ \"understood\": true, \"steps\": [ { \"command\": \"git\", ] }");

    const AIGitPlan plan = ConversationalGit::parseAIResponse(input);

    // 非法 JSON → 不能解析 steps，应 fallback 为纯文本
    QVERIFY(plan.steps.isEmpty());
    QCOMPARE(plan.chatMessage, input.trimmed());
}

// ═══════════════════════════════════════════════════════════════════
//  buildAIPrompt 测试
// ═══════════════════════════════════════════════════════════════════

void TestConversationalGit::testBuildAIPrompt_containsUserIntent()
{
    const QString repoPath = QStringLiteral("/tmp/test-repo");
    const QString userIntent = QStringLiteral("帮我创建一个 feature 分支");

    const QString prompt = ConversationalGit::buildAIPrompt(repoPath, userIntent);

    // 必须包含用户意图
    QVERIFY(prompt.contains(userIntent));
    // 必须包含 Git 上下文标题
    QVERIFY(prompt.contains(QStringLiteral("Git 仓库状态")));
    // 必须包含 AI 角色定义
    QVERIFY(prompt.contains(QStringLiteral("AI 编程助手")));
}

void TestConversationalGit::testBuildAIPrompt_withChatHistory()
{
    const QString repoPath = QStringLiteral("/tmp/test-repo");
    const QString userIntent = QStringLiteral("推送一下");
    const QStringList history = {
        QStringLiteral("用户: 当前在哪个分支？"),
        QStringLiteral("AI: 你当前在 main 分支。"),
        QStringLiteral("用户: 推送一下"),
    };

    const QString prompt = ConversationalGit::buildAIPrompt(
        repoPath, userIntent, history);

    // 必须包含对话历史标题
    QVERIFY(prompt.contains(QStringLiteral("对话历史")));
    // 必须包含历史内容（最近 10 条）
    QVERIFY(prompt.contains(QStringLiteral("当前在哪个分支")));
    QVERIFY(prompt.contains(QStringLiteral("main 分支")));
    // 历史超出 10 条时只保留最后 10 条
}

QTEST_MAIN(TestConversationalGit)
#include "test_conversational_git.moc"
