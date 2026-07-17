#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "conflict_resolver.h"

class TestConflictResolver : public QObject
{
    Q_OBJECT

private slots:
    // ── buildAIRequest ──
    void testBuildAIRequest();
    void testBuildAIRequest_multipleFiles();
    void testBuildAIRequest_emptyFiles();
    void testBuildAIRequest_multipleBlocksInOneFile();

    // ── parseAIResponse ──
    void testParseAIResponse_validArray();
    void testParseAIResponse_emptyArray();
    void testParseAIResponse_emptyResponse();
    void testParseAIResponse_missingBrackets();
    void testParseAIResponse_invalidBlockIndex();
    void testParseAIResponse_wrongFilePath();
    void testParseAIResponse_partialValid();

    // ── parseConflictMarkers（冲突标记解析） ──
    void testParseConflictMarkers_empty();
    void testParseConflictMarkers_singleBlock();
    void testParseConflictMarkers_multipleBlocks();
    void testParseConflictMarkers_noMarkers();
    void testParseConflictMarkers_defaultLabels();
    void testParseConflictMarkers_customLabels();
    void testParseConflictMarkers_multilineContent();
    void testParseConflictMarkers_consecutiveBlocks();
    void testParseConflictMarkers_missingEnd();     // 未闭合 → 不视为有效块
    void testParseConflictMarkers_onlySeparator();  // 仅有 ======= 无开始和结束
    void testParseConflictMarkers_lineNumbers();    // 验证行号计算
};

// ═══════════════════════════════════════════════════════════════════
//  辅助函数
// ═══════════════════════════════════════════════════════════════════

/// 构造一个简单的 ConflictBlock
static ConflictBlock makeBlock(int index, int start, int end,
                                const QString &ours, const QString &theirs,
                                const QString &labelOurs = QStringLiteral("HEAD"),
                                const QString &labelTheirs = QStringLiteral("feature"))
{
    ConflictBlock b;
    b.index = index;
    b.startLine = start;
    b.endLine = end;
    b.oursContent = ours;
    b.theirsContent = theirs;
    b.labelOurs = labelOurs;
    b.labelTheirs = labelTheirs;
    return b;
}

/// 构造一个 ConflictFile
static ConflictFile makeFile(const QString &path,
                              const QVector<ConflictBlock> &blocks)
{
    ConflictFile f;
    f.filePath = path;
    f.blocks = blocks;
    f.fullContent = QStringLiteral("dummy content");
    return f;
}

// ═══════════════════════════════════════════════════════════════════
//  buildAIRequest 测试
// ═══════════════════════════════════════════════════════════════════

void TestConflictResolver::testBuildAIRequest()
{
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

    const QString result = ConflictResolver::buildAIRequest(files, userIntent);

    QVERIFY(result.contains(userIntent));
    QVERIFY(result.contains(QStringLiteral("src/main.cpp")));
    QVERIFY(result.contains(QStringLiteral("<<<<<<< HEAD")));
    QVERIFY(result.contains(QStringLiteral("=======")));
    QVERIFY(result.contains(QStringLiteral(">>>>>>> feature-branch")));
    QVERIFY(result.contains(QStringLiteral("int oldValue = 0;")));
    QVERIFY(result.contains(QStringLiteral("int newValue = 42;")));
    QVERIFY(result.contains(QStringLiteral("冲突 #1")));
    QVERIFY(result.contains(QStringLiteral("JSON")));
}

void TestConflictResolver::testBuildAIRequest_multipleFiles()
{
    ConflictFile f1 = makeFile(QStringLiteral("src/a.cpp"), {
        makeBlock(0, 5, 15, QStringLiteral("ours_a"), QStringLiteral("theirs_a"))
    });
    ConflictFile f2 = makeFile(QStringLiteral("src/b.h"), {
        makeBlock(0, 20, 30, QStringLiteral("ours_b"), QStringLiteral("theirs_b"))
    });

    const QVector<ConflictFile> files = { f1, f2 };
    const QString result = ConflictResolver::buildAIRequest(
        files, QStringLiteral("合并"));

    // 两个文件的路径都应出现在 prompt 中
    QVERIFY(result.contains(QStringLiteral("src/a.cpp")));
    QVERIFY(result.contains(QStringLiteral("src/b.h")));
    // 两个文件的冲突内容都应出现
    QVERIFY(result.contains(QStringLiteral("ours_a")));
    QVERIFY(result.contains(QStringLiteral("theirs_b")));
}

void TestConflictResolver::testBuildAIRequest_emptyFiles()
{
    const QString result = ConflictResolver::buildAIRequest(
        {}, QStringLiteral("无冲突"));

    // 空文件列表不应崩溃，仍应返回包含用户意图和 JSON 要求的 prompt
    QVERIFY(result.contains(QStringLiteral("JSON")));
    QVERIFY(result.contains(QStringLiteral("无冲突")));
}

void TestConflictResolver::testBuildAIRequest_multipleBlocksInOneFile()
{
    ConflictFile f = makeFile(QStringLiteral("src/main.cpp"), {
        makeBlock(0, 10, 20, QStringLiteral("block0_ours"), QStringLiteral("block0_theirs")),
        makeBlock(1, 30, 40, QStringLiteral("block1_ours"), QStringLiteral("block1_theirs")),
        makeBlock(2, 50, 60, QStringLiteral("block2_ours"), QStringLiteral("block2_theirs"))
    });

    const QString result = ConflictResolver::buildAIRequest(
        {f}, QStringLiteral("解决冲突"));

    // 三个冲突块都应被编号
    QVERIFY(result.contains(QStringLiteral("冲突 #1")));
    QVERIFY(result.contains(QStringLiteral("冲突 #2")));
    QVERIFY(result.contains(QStringLiteral("冲突 #3")));
    // 文件提示应有 3 处冲突
    QVERIFY(result.contains(QStringLiteral("3 处冲突")));
}

// ═══════════════════════════════════════════════════════════════════
//  parseAIResponse 测试
// ═══════════════════════════════════════════════════════════════════

void TestConflictResolver::testParseAIResponse_validArray()
{
    const ConflictFile f = makeFile(QStringLiteral("src/main.cpp"), {
        makeBlock(0, 10, 25, QStringLiteral("int a = 1;"), QStringLiteral("int a = 2;")),
        makeBlock(1, 40, 55, QStringLiteral("return x;"), QStringLiteral("return y;"))
    });
    const QVector<ConflictFile> files = { f };

    const QString response = QStringLiteral(
        "[\n"
        "  {\n"
        "    \"file\": \"src/main.cpp\",\n"
        "    \"blockIndex\": 0,\n"
        "    \"resolvedCode\": \"int a = 2;\",\n"
        "    \"reason\": \"使用 feature 分支的新值\"\n"
        "  },\n"
        "  {\n"
        "    \"file\": \"src/main.cpp\",\n"
        "    \"blockIndex\": 1,\n"
        "    \"resolvedCode\": \"return y;\",\n"
        "    \"reason\": \"统一使用新返回值\"\n"
        "  }\n"
        "]");

    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(response, files);

    QCOMPARE(resolutions.size(), 2);
    QCOMPARE(resolutions[0].filePath, QStringLiteral("src/main.cpp"));
    QCOMPARE(resolutions[0].blockIndex, 0);
    QCOMPARE(resolutions[0].resolvedCode, QStringLiteral("int a = 2;"));
    QCOMPARE(resolutions[0].reason, QStringLiteral("使用 feature 分支的新值"));
    QCOMPARE(resolutions[1].blockIndex, 1);
    QCOMPARE(resolutions[1].resolvedCode, QStringLiteral("return y;"));
}

void TestConflictResolver::testParseAIResponse_emptyArray()
{
    const ConflictFile f = makeFile(QStringLiteral("src/a.cpp"), {
        makeBlock(0, 1, 5, QStringLiteral("a"), QStringLiteral("b"))
    });

    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(QStringLiteral("[]"), {f});

    QCOMPARE(resolutions.size(), 0);
}

void TestConflictResolver::testParseAIResponse_emptyResponse()
{
    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(QString(), {});

    QCOMPARE(resolutions.size(), 0);
}

void TestConflictResolver::testParseAIResponse_missingBrackets()
{
    const ConflictFile f = makeFile(QStringLiteral("src/a.cpp"), {
        makeBlock(0, 1, 5, QStringLiteral("a"), QStringLiteral("b"))
    });

    // 没有 [ ] 的响应 → 无法解析
    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(
            QStringLiteral("解析成功，无需合并"), {f});

    QCOMPARE(resolutions.size(), 0);
}

void TestConflictResolver::testParseAIResponse_invalidBlockIndex()
{
    const ConflictFile f = makeFile(QStringLiteral("src/main.cpp"), {
        makeBlock(0, 10, 25, QStringLiteral("a"), QStringLiteral("b"))
    });
    // 只有 1 个 block（index=0），但 AI 返回了 index=5

    const QString response = QStringLiteral(
        "[\n"
        "  {\"file\": \"src/main.cpp\", \"blockIndex\": 5, "
        "\"resolvedCode\": \"bad\", \"reason\": \"无效索引\"}\n"
        "]");

    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(response, {f});

    // blockIndex 5 超出范围，应被过滤掉
    QCOMPARE(resolutions.size(), 0);
}

void TestConflictResolver::testParseAIResponse_wrongFilePath()
{
    const ConflictFile f = makeFile(QStringLiteral("src/real.cpp"), {
        makeBlock(0, 10, 25, QStringLiteral("a"), QStringLiteral("b"))
    });

    const QString response = QStringLiteral(
        "[\n"
        "  {\"file\": \"src/ghost.cpp\", \"blockIndex\": 0, "
        "\"resolvedCode\": \"ghost\", \"reason\": \"不存在的文件\"}\n"
        "]");

    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(response, {f});

    // filePath 不匹配 → 过滤掉
    QCOMPARE(resolutions.size(), 0);
}

void TestConflictResolver::testParseAIResponse_partialValid()
{
    ConflictFile f1 = makeFile(QStringLiteral("src/a.cpp"), {
        makeBlock(0, 10, 20, QStringLiteral("a1"), QStringLiteral("a2"))
    });
    ConflictFile f2 = makeFile(QStringLiteral("src/b.cpp"), {
        makeBlock(0, 30, 40, QStringLiteral("b1"), QStringLiteral("b2"))
    });

    const QString response = QStringLiteral(
        "[\n"
        "  {\"file\": \"src/a.cpp\", \"blockIndex\": 0, "
        "\"resolvedCode\": \"valid\", \"reason\": \"ok\"},\n"
        "  {\"file\": \"src/missing.cpp\", \"blockIndex\": 0, "
        "\"resolvedCode\": \"bad\", \"reason\": \"文件不存在\"}\n"
        "]");

    const QVector<ConflictResolution> resolutions =
        ConflictResolver::parseAIResponse(response, {f1, f2});

    // 只有 a.cpp 的解析有效，missing.cpp 应被过滤
    QCOMPARE(resolutions.size(), 1);
    QCOMPARE(resolutions[0].filePath, QStringLiteral("src/a.cpp"));
    QCOMPARE(resolutions[0].resolvedCode, QStringLiteral("valid"));
}

// ═══════════════════════════════════════════════════════════════════
//  parseConflictMarkers 测试
// ═══════════════════════════════════════════════════════════════════

void TestConflictResolver::testParseConflictMarkers_empty()
{
    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(QString());
    QVERIFY(blocks.isEmpty());
}

void TestConflictResolver::testParseConflictMarkers_singleBlock()
{
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "int a = 1;\n"
        "=======\n"
        "int a = 2;\n"
        ">>>>>>> feature\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks[0].index, 0);
    QCOMPARE(blocks[0].startLine, 1);
    QCOMPARE(blocks[0].endLine, 5);
    QCOMPARE(blocks[0].labelOurs, QStringLiteral("HEAD"));
    QCOMPARE(blocks[0].labelTheirs, QStringLiteral("feature"));
    QCOMPARE(blocks[0].oursContent, QStringLiteral("int a = 1;"));
    QCOMPARE(blocks[0].theirsContent, QStringLiteral("int a = 2;"));
}

void TestConflictResolver::testParseConflictMarkers_multipleBlocks()
{
    const QString content = QStringLiteral(
        "prefix line\n"
        "<<<<<<< HEAD\n"
        "ours block 1\n"
        "=======\n"
        "theirs block 1\n"
        ">>>>>>> branch\n"
        "middle line\n"
        "<<<<<<< HEAD\n"
        "ours block 2\n"
        "=======\n"
        "theirs block 2\n"
        ">>>>>>> branch\n"
        "suffix line\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 2);
    QCOMPARE(blocks[0].index, 0);
    QCOMPARE(blocks[0].oursContent, QStringLiteral("ours block 1"));
    QCOMPARE(blocks[1].index, 1);
    QCOMPARE(blocks[1].oursContent, QStringLiteral("ours block 2"));
}

void TestConflictResolver::testParseConflictMarkers_noMarkers()
{
    // 普通代码，没有任何冲突标记
    const QString content = QStringLiteral(
        "#include <iostream>\n"
        "int main() {\n"
        "    return 0;\n"
        "}\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QVERIFY(blocks.isEmpty());
}

void TestConflictResolver::testParseConflictMarkers_defaultLabels()
{
    // <<<<<<< 后面没有标签 → 默认 HEAD
    // >>>>>>> 后面没有标签 → 默认 MERGE_HEAD
    const QString content = QStringLiteral(
        "<<<<<<<\n"
        "ours\n"
        "=======\n"
        "theirs\n"
        ">>>>>>>\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks[0].labelOurs, QStringLiteral("HEAD"));
    QCOMPARE(blocks[0].labelTheirs, QStringLiteral("MERGE_HEAD"));
}

void TestConflictResolver::testParseConflictMarkers_customLabels()
{
    // 验证自定义标签名
    const QString content = QStringLiteral(
        "<<<<<<< feature-login\n"
        "login code v1\n"
        "=======\n"
        "login code v2\n"
        ">>>>>>> main\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks[0].labelOurs, QStringLiteral("feature-login"));
    QCOMPARE(blocks[0].labelTheirs, QStringLiteral("main"));
}

void TestConflictResolver::testParseConflictMarkers_multilineContent()
{
    // 冲突块内有多行代码
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "line 1\n"
        "line 2\n"
        "line 3\n"
        "=======\n"
        "line A\n"
        "line B\n"
        ">>>>>>> branch\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 1);
    // ours 内容：line 1\nline 2\nline 3
    QVERIFY(blocks[0].oursContent.contains(QStringLiteral("line 1")));
    QVERIFY(blocks[0].oursContent.contains(QStringLiteral("line 3")));
    // theirs 内容：line A\nline B
    QVERIFY(blocks[0].theirsContent.contains(QStringLiteral("line A")));
    QVERIFY(blocks[0].theirsContent.contains(QStringLiteral("line B")));
}

void TestConflictResolver::testParseConflictMarkers_consecutiveBlocks()
{
    // 两个连续的冲突块，中间没有其他行
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "ours1\n"
        "=======\n"
        "theirs1\n"
        ">>>>>>> branch\n"
        "<<<<<<< HEAD\n"
        "ours2\n"
        "=======\n"
        "theirs2\n"
        ">>>>>>> branch\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 2);
    QCOMPARE(blocks[0].index, 0);
    QCOMPARE(blocks[1].index, 1);
}

void TestConflictResolver::testParseConflictMarkers_missingEnd()
{
    // 有 <<<<<<< 和 ======= 但没有 >>>>>>> → 不视为有效冲突块
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "ours content\n"
        "=======\n"
        "theirs content\n");
    // 没有 >>>>>>>

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    // 未闭合的块不应被识别
    QCOMPARE(blocks.size(), 0);
}

void TestConflictResolver::testParseConflictMarkers_onlySeparator()
{
    // 仅有 ======= 行，没有冲突标记开始/结束
    const QString content = QStringLiteral(
        "code before\n"
        "=======\n"
        "code after\n");

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QVERIFY(blocks.isEmpty());
}

void TestConflictResolver::testParseConflictMarkers_lineNumbers()
{
    // 验证行号计算（1-based）
    const QString content = QStringLiteral(
        "line 1\n"          // line 1
        "line 2\n"          // line 2
        "<<<<<<< HEAD\n"    // line 3
        "ours\n"            // line 4
        "=======\n"         // line 5
        "theirs\n"          // line 6
        ">>>>>>> feat\n"    // line 7
        "line 8\n");        // line 8

    const QVector<ConflictBlock> blocks =
        ConflictResolver::parseConflictMarkers(content);

    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks[0].startLine, 3);  // <<<<<<< 在第 3 行
    QCOMPARE(blocks[0].endLine, 7);    // >>>>>>> 在第 7 行
}

QTEST_MAIN(TestConflictResolver)
#include "test_conflict_resolver.moc"
