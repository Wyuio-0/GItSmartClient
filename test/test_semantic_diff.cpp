#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>

#include "semantic_diff.h"

class TestSemanticDiff : public QObject
{
    Q_OBJECT

private slots:
    /// 测试 parseResponse：合法 JSON → 正确解析出所有字段
    void testParseResponse_validJson();

    /// 测试 parseResponse：空字符串 → success = false
    void testParseResponse_emptyInput();

    /// 测试 parseResponse：乱码非法 JSON → success = false
    void testParseResponse_malformedJson();
};

// ═══════════════════════════════════════════════════════════════════
//  testParseResponse_validJson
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

// ═══════════════════════════════════════════════════════════════════
//  testParseResponse_emptyInput
// ═══════════════════════════════════════════════════════════════════
void TestSemanticDiff::testParseResponse_emptyInput()
{
    const SemanticDiffResult result = SemanticDiff::parseResponse(QString());

    QVERIFY(!result.success);
    QVERIFY(result.summary.isEmpty());
    QVERIFY(result.intentAnalysis.isEmpty());
    QVERIFY(result.keyChanges.isEmpty());
    QVERIFY(result.suggestions.isEmpty());
}

// ═══════════════════════════════════════════════════════════════════
//  testParseResponse_malformedJson
// ═══════════════════════════════════════════════════════════════════
void TestSemanticDiff::testParseResponse_malformedJson()
{
    const QString input = QStringLiteral("这根本不是 JSON，一堆乱码！！！~~~");

    const SemanticDiffResult result = SemanticDiff::parseResponse(input);

    QVERIFY(!result.success);
    QVERIFY(result.summary.isEmpty());
    QVERIFY(result.keyChanges.isEmpty());
}

QTEST_MAIN(TestSemanticDiff)
#include "test_semantic_diff.moc"
