#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "conflict_resolver.h"

class TestConflictResolver : public QObject
{
    Q_OBJECT

private slots:
    /// 测试 buildAIRequest：传入冲突数据，验证 prompt 包含预期内容
    void testBuildAIRequest();
};

// ═══════════════════════════════════════════════════════════════════
//  testBuildAIRequest
// ═══════════════════════════════════════════════════════════════════
void TestConflictResolver::testBuildAIRequest()
{
    // ── 准备测试数据 ──
    ConflictBlock block;
    block.index = 0;
    block.startLine = 10;
    block.endLine = 25;
    block.labelOurs = "HEAD";
    block.labelTheirs = "feature-branch";
    block.oursContent = QStringLiteral("int oldValue = 0;");
    block.theirsContent = QStringLiteral("int newValue = 42;");

    ConflictFile file;
    file.filePath = QStringLiteral("src/main.cpp");
    file.blocks.append(block);

    const QVector<ConflictFile> files = { file };
    const QString userIntent = QStringLiteral("合并 feature-branch 到 main");

    // ── 执行 ──
    const QString result = ConflictResolver::buildAIRequest(files, userIntent);

    // ── 验证 ──
    // 应该包含用户意图
    QVERIFY(result.contains(userIntent));
    // 应该包含文件路径
    QVERIFY(result.contains(QStringLiteral("src/main.cpp")));
    // 应该包含冲突标记和标签
    QVERIFY(result.contains(QStringLiteral("<<<<<<< HEAD")));
    QVERIFY(result.contains(QStringLiteral("=======")));
    QVERIFY(result.contains(QStringLiteral(">>>>>>> feature-branch")));
    // 应该包含双方的内容
    QVERIFY(result.contains(QStringLiteral("int oldValue = 0;")));
    QVERIFY(result.contains(QStringLiteral("int newValue = 42;")));
    // 应该包含冲突序号
    QVERIFY(result.contains(QStringLiteral("冲突 #1")));
    // 应该要求返回 JSON
    QVERIFY(result.contains(QStringLiteral("JSON")));
}

QTEST_MAIN(TestConflictResolver)
#include "test_conflict_resolver.moc"
