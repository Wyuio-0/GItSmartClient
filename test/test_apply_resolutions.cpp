#include <QtTest>

#include "conflict_resolver.h"

// ══════════════════════════════════════════════════════════════════════
//  测试 ConflictResolver::applyResolutions
//
//  该函数接受一个 ConflictFile（含冲突标记的完整文本）和一组已接受的
//  ConflictResolution，把对应冲突块替换为已解决的代码，返回最终文本。
//  不依赖 Git 或网络，是纯字符串操作。
// ══════════════════════════════════════════════════════════════════════

class TestApplyResolutions : public QObject
{
    Q_OBJECT

    // 辅助：构造一条已接受的解决方案
    ConflictResolution accepted(int blockIndex, const QString &resolvedCode) const
    {
        ConflictResolution r;
        r.filePath = m_filePath;
        r.blockIndex = blockIndex;
        r.resolvedCode = resolvedCode;
        r.reason = QStringLiteral("test");
        r.accepted = true;
        return r;
    }

    // 辅助：构造一条「未接受」的解决方案
    ConflictResolution rejected(int blockIndex) const
    {
        ConflictResolution r;
        r.filePath = m_filePath;
        r.blockIndex = blockIndex;
        r.accepted = false;
        return r;
    }

    // 辅助：构造 ConflictFile（仅需 filePath + fullContent，applyResolutions
    // 不依赖 pre-parsed blocks，它自己扫描 fullContent 中的标记。）
    ConflictFile makeFile(const QString &content) const
    {
        ConflictFile f;
        f.filePath = m_filePath;
        f.fullContent = content;
        return f;
    }

    const QString m_filePath = QStringLiteral("src/main.cpp");

private slots:
    // ── 空输入 ──
    void test_emptyContent_noResolutions();
    void test_normalContent_noConflictMarkers();

    // ── 单个冲突块 ──
    void test_singleBlock_accepted();
    void test_singleBlock_notAccepted();
    void test_singleBlock_multilineReplacement();

    // ── 多个冲突块 ──
    void test_twoBlocks_acceptBoth();
    void test_twoBlocks_acceptSecondOnly();
    void test_twoBlocks_acceptNone();

    // ── 边界情况 ──
    void test_blockAtStartOfFile();
    void test_blockAtEndOfFile();
    void test_filePathMismatch_ignored();
    void test_resolutionDifferentFilePath_ignored();
};

// ══════════════════════════════════════════════════════════════════════
//  空输入 / 无冲突标记
// ══════════════════════════════════════════════════════════════════════

void TestApplyResolutions::test_emptyContent_noResolutions()
{
    // 空内容 + 空 resolution → 返回空
    ConflictFile f = makeFile(QString());
    const QString result = ConflictResolver::applyResolutions(f, {});
    QCOMPARE(result, QString());
}

void TestApplyResolutions::test_normalContent_noConflictMarkers()
{
    // 普通代码，没有冲突标记 → 原样返回
    const QString content = QStringLiteral(
        "#include <iostream>\n"
        "int main() { return 0; }\n");
    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("int main() { return 42; }"))
    });
    // 没有冲突标记，blockIdx 永远不会匹配 → replaceMap 虽然非空但无法应用 → 实际上 replaceMap 有值但不会被用到
    // 更正：replaceMap 有值（因为 accepted），但扫描 fullContent 时找不到 <<<<<<<
    //   → blockIdx 不会递增，replaceMap 中的数据永远用不到
    //   → 结果还是原内容
    QCOMPARE(result, content);
}

// ══════════════════════════════════════════════════════════════════════
//  单个冲突块
// ══════════════════════════════════════════════════════════════════════

void TestApplyResolutions::test_singleBlock_accepted()
{
    // 一个冲突块 → 替换为已解决的代码
    const QString content = QStringLiteral(
        "int x = 0;\n"
        "<<<<<<< HEAD\n"
        "int old = 1;\n"
        "=======\n"
        "int newFeature = 42;\n"
        ">>>>>>> feature\n"
        "return x;\n");

    const QString expected = QStringLiteral(
        "int x = 0;\n"
        "int result = 99;\n"
        "return x;\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("int result = 99;"))
    });
    QCOMPARE(result, expected);
}

void TestApplyResolutions::test_singleBlock_notAccepted()
{
    // 有一个 resolution 但 accepted=false → 保留原始冲突标记
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "int a = 1;\n"
        "=======\n"
        "int a = 2;\n"
        ">>>>>>> branch\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        rejected(0)
    });
    QCOMPARE(result, content);
}

void TestApplyResolutions::test_singleBlock_multilineReplacement()
{
    // 替换结果有多行
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "int x = 1;\n"
        "=======\n"
        "int x = 2;\n"
        ">>>>>>> branch\n");

    const QString expected = QStringLiteral(
        "int x = 1;\n"
        "int y = 2;\n"
        "int z = 3;\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("int x = 1;\nint y = 2;\nint z = 3;"))
    });
    QCOMPARE(result, expected);
}

// ══════════════════════════════════════════════════════════════════════
//  多个冲突块
// ══════════════════════════════════════════════════════════════════════

void TestApplyResolutions::test_twoBlocks_acceptBoth()
{
    const QString content = QStringLiteral(
        "line1\n"
        "<<<<<<< HEAD\n"
        "int a = 1;\n"
        "=======\n"
        "int a = 2;\n"
        ">>>>>>> b1\n"
        "middle\n"
        "<<<<<<< HEAD\n"
        "int b = 3;\n"
        "=======\n"
        "int b = 4;\n"
        ">>>>>>> b2\n"
        "line2\n");

    const QString expected = QStringLiteral(
        "line1\n"
        "int a = 10;\n"
        "middle\n"
        "int b = 30;\n"
        "line2\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("int a = 10;")),
        accepted(1, QStringLiteral("int b = 30;"))
    });
    QCOMPARE(result, expected);
}

void TestApplyResolutions::test_twoBlocks_acceptSecondOnly()
{
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "v1\n"
        "=======\n"
        "v2\n"
        ">>>>>>> b1\n"
        "separator\n"
        "<<<<<<< HEAD\n"
        "v3\n"
        "=======\n"
        "v4\n"
        ">>>>>>> b2\n");

    const QString expected = QStringLiteral(
        "<<<<<<< HEAD\n"
        "v1\n"
        "=======\n"
        "v2\n"
        ">>>>>>> b1\n"
        "separator\n"
        "REPLACED\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(1, QStringLiteral("REPLACED"))
    });
    QCOMPARE(result, expected);
}

void TestApplyResolutions::test_twoBlocks_acceptNone()
{
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "a\n"
        "=======\n"
        "b\n"
        ">>>>>>> x\n"
        "<<<<<<< HEAD\n"
        "c\n"
        "=======\n"
        "d\n"
        ">>>>>>> y\n");

    ConflictFile f = makeFile(content);
    // 全部 rejected → 原内容不变
    const QString result = ConflictResolver::applyResolutions(f, {
        rejected(0), rejected(1)
    });
    QCOMPARE(result, content);
}

// ══════════════════════════════════════════════════════════════════════
//  边界情况
// ══════════════════════════════════════════════════════════════════════

void TestApplyResolutions::test_blockAtStartOfFile()
{
    // 冲突块从文件第一行开始
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "old\n"
        "=======\n"
        "new\n"
        ">>>>>>> feat\n"
        "trailing\n");

    const QString expected = QStringLiteral(
        "fixed\n"
        "trailing\n");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("fixed"))
    });
    QCOMPARE(result, expected);
}

void TestApplyResolutions::test_blockAtEndOfFile()
{
    // 冲突块在文件末尾（后面无换行）
    const QString content = QStringLiteral(
        "header\n"
        "<<<<<<< HEAD\n"
        "old\n"
        "=======\n"
        "new\n"
        ">>>>>>> feat");

    const QString expected = QStringLiteral(
        "header\n"
        "resolved");

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        accepted(0, QStringLiteral("resolved"))
    });
    QCOMPARE(result, expected);
}

void TestApplyResolutions::test_filePathMismatch_ignored()
{
    // resolution 的 filePath 与 conflictFile 不匹配 → 即使 accepted 也被忽略
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "old\n"
        "=======\n"
        "new\n"
        ">>>>>>> feat\n");

    ConflictResolution r;
    r.filePath = QStringLiteral("other/file.cpp");  // 不同路径
    r.blockIndex = 0;
    r.resolvedCode = QStringLiteral("SHOULD NOT APPEAR");
    r.reason = QStringLiteral("test");
    r.accepted = true;

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {r});
    QCOMPARE(result, content);  // 原样不变
}

void TestApplyResolutions::test_resolutionDifferentFilePath_ignored()
{
    // 多个 resolution 中只有文件路径匹配的才生效
    const QString content = QStringLiteral(
        "<<<<<<< HEAD\n"
        "old\n"
        "=======\n"
        "new\n"
        ">>>>>>> feat\n");

    ConflictResolution r1;
    r1.filePath = QStringLiteral("other/file.cpp");
    r1.blockIndex = 0;
    r1.resolvedCode = QStringLiteral("WRONG");
    r1.accepted = true;

    ConflictFile f = makeFile(content);
    const QString result = ConflictResolver::applyResolutions(f, {
        r1,
        accepted(0, QStringLiteral("CORRECT"))
    });
    QCOMPARE(result, QStringLiteral("CORRECT\n"));
}

QTEST_MAIN(TestApplyResolutions)
#include "test_apply_resolutions.moc"
