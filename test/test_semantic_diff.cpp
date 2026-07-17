#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>

#include "semantic_diff.h"

class TestSemanticDiff : public QObject
{
    Q_OBJECT

private slots:
    // ── buildPrompt ──
    void testBuildPrompt_containsFilePathAndDiff();

    // ── parseResponse ──
    void testParseResponse_validJson();
    void testParseResponse_emptyInput();
    void testParseResponse_malformedJson();
    void testParseResponse_jsonWithMarkdownWrapper();
    void testParseResponse_partialJson();
    void testParseResponse_onlyWhitespace();
    void testParseResponse_missingOptionalFields();
    void testParseResponse_extraUnknownFields();
};

// ═══════════════════════════════════════════════════════════════════
//  buildPrompt 测试
// ═══════════════════════════════════════════════════════════════════

void TestSemanticDiff::testBuildPrompt_containsFilePathAndDiff()
{
    const QString filePath = QStringLiteral("src/utils/parser.cpp");
    const QString diff = QStringLiteral("@@ -10,5 +10,7 @@\n int x = 0;\n+int y = 1;");

    const QString prompt = SemanticDiff::buildPrompt(filePath, diff);

    // 必须包含文件路径
    QVERIFY(prompt.contains(filePath));
    // 必须包含 diff 内容
    QVERIFY(prompt.contains(diff));
    // 必须要求返回 JSON
    QVERIFY(prompt.contains(QStringLiteral("JSON"), Qt::CaseInsensitive));
    // 应提及"语义"或"意图"
    QVERIFY(prompt.contains(QStringLiteral("语义")) || prompt.contains(QStringLiteral("意图")));
}

// ═══════════════════════════════════════════════════════════════════
//  parseResponse 测试
// ═══════════════════════════════════════════════════════════════════

void TestSemanticDiff::testParseResponse_validJson()
{
    const QString input = R"({
        "summary": "重构用户登录模块，提升安全性",
        "intentAnalysis": "将明文密码存储替换为哈希存储，增加了 salt 字段",
        "keyChanges": ["新增 PasswordHash 工具类", "User 表增加 salt 字段"],
        "impactAssessment": "影响登录、注册、密码重置三个模块",
        "suggestions": ["建议对存量用户做一次性密码迁移"]
    })";

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(result.success);
    QCOMPARE(result.summary, QStringLiteral("重构用户登录模块，提升安全性"));
    QCOMPARE(result.intentAnalysis,
             QStringLiteral("将明文密码存储替换为哈希存储，增加了 salt 字段"));
    QCOMPARE(result.keyChanges.size(), 2);
    QCOMPARE(result.keyChanges.at(0), QStringLiteral("新增 PasswordHash 工具类"));
    QCOMPARE(result.keyChanges.at(1), QStringLiteral("User 表增加 salt 字段"));
    QVERIFY(!result.impactAssessment.isEmpty());
    QCOMPARE(result.suggestions.size(), 1);
    QVERIFY(!result.rawResponse.isEmpty());
}

void TestSemanticDiff::testParseResponse_emptyInput()
{
    const SemanticDiffResult result = SemanticDiff::parseResponse(QString());

    QVERIFY(!result.success);
    QVERIFY(result.summary.isEmpty());
    QVERIFY(result.intentAnalysis.isEmpty());
    QVERIFY(result.keyChanges.isEmpty());
    QVERIFY(result.suggestions.isEmpty());
}

void TestSemanticDiff::testParseResponse_malformedJson()
{
    const QString input = QStringLiteral("这根本不是 JSON，一堆乱码！！！~~~");

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(!result.success);
    QVERIFY(result.summary.isEmpty());
    QVERIFY(result.keyChanges.isEmpty());
}

void TestSemanticDiff::testParseResponse_jsonWithMarkdownWrapper()
{
    // AI 经常返回 ```json ... ``` 包裹的 JSON
    const QString input = QStringLiteral(
        "好的，以下是分析结果：\n\n"
        "```json\n"
        "{\n"
        "  \"summary\": \"修复空指针崩溃\",\n"
        "  \"intentAnalysis\": \"在访问指针前添加空检查\",\n"
        "  \"keyChanges\": [\"添加 nullptr 判断\"],\n"
        "  \"impactAssessment\": \"低风险\",\n"
        "  \"suggestions\": []\n"
        "}\n"
        "```");

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(result.success);
    QCOMPARE(result.summary, QStringLiteral("修复空指针崩溃"));
    QCOMPARE(result.intentAnalysis, QStringLiteral("在访问指针前添加空检查"));
    QCOMPARE(result.keyChanges.size(), 1);
    QCOMPARE(result.keyChanges.at(0), QStringLiteral("添加 nullptr 判断"));
}

void TestSemanticDiff::testParseResponse_partialJson()
{
    // AI 有时会在 JSON 前后加说明文字
    const QString input = QStringLiteral(
        "这是我对代码变更的分析：\n"
        "{\n"
        "  \"summary\": \"优化数据库查询\",\n"
        "  \"intentAnalysis\": \"添加索引以加速查询\"\n"
        "}\n"
        "希望这对你有帮助。");

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(result.success);
    QCOMPARE(result.summary, QStringLiteral("优化数据库查询"));
    QCOMPARE(result.intentAnalysis, QStringLiteral("添加索引以加速查询"));
    // 未提供的字段应为空
    QVERIFY(result.keyChanges.isEmpty());
    QVERIFY(result.impactAssessment.isEmpty());
}

void TestSemanticDiff::testParseResponse_onlyWhitespace()
{
    const SemanticDiffResult result = SemanticDiff::parseResponse(
        QStringLiteral("   \n\t\n   "));

    QVERIFY(!result.success);
    QVERIFY(result.summary.isEmpty());
}

void TestSemanticDiff::testParseResponse_missingOptionalFields()
{
    // 只有 summary，其他可选字段缺失
    const QString input = R"({
        "summary": "简单的格式化改动"
    })";

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(result.success);  // summary 不为空，应成功
    QCOMPARE(result.summary, QStringLiteral("简单的格式化改动"));
    QVERIFY(result.intentAnalysis.isEmpty());
    QVERIFY(result.keyChanges.isEmpty());
    QVERIFY(result.impactAssessment.isEmpty());
    QVERIFY(result.suggestions.isEmpty());
}

void TestSemanticDiff::testParseResponse_extraUnknownFields()
{
    // JSON 中有额外的未知字段 → 不应影响解析
    const QString input = R"({
        "summary": "测试未知字段",
        "intentAnalysis": "验证解析器健壮性",
        "unknownField": "这个字段不应该导致解析失败",
        "nestedObj": {"a": 1},
        "keyChanges": [],
        "impactAssessment": "",
        "suggestions": []
    })";

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(result.success);
    QCOMPARE(result.summary, QStringLiteral("测试未知字段"));
    QCOMPARE(result.intentAnalysis, QStringLiteral("验证解析器健壮性"));
}

QTEST_MAIN(TestSemanticDiff)
#include "test_semantic_diff.moc"
