#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>

#include "conversational_git.h"

class TestConversationalGit : public QObject
{
    Q_OBJECT

private slots:
    /// 测试 parseAIResponse：合法 JSON → 正确解析出 AIGitPlan
    void testParseAIResponse_validJson();
};

// ═══════════════════════════════════════════════════════════════════
//  testParseAIResponse_validJson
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

    // 验证 understood
    QVERIFY(plan.understood);
    // 不需要追问
    QVERIFY(!plan.needsClarification);
    QVERIFY(plan.clarificationQuestion.isEmpty());
    // 解释不为空
    QCOMPARE(plan.explanation, QStringLiteral("将当前修改暂存并提交"));
    // 步骤数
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

QTEST_MAIN(TestConversationalGit)
#include "test_conversational_git.moc"
