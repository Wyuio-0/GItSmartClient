#include <QtTest>

#include "commit_graph_delegate.h"

// ══════════════════════════════════════════════════════════════════════
//  辅助：在 row.edges 中查找第一条符合条件的边
// ══════════════════════════════════════════════════════════════════════
namespace {

/// 快速构造一个只有必要字段的 CommitInfo
static GitService::CommitInfo makeCommit(const QString &hash,
                                          const QStringList &parents = {})
{
    GitService::CommitInfo c;
    c.hash = hash;
    c.parents = parents;
    return c;
}

/// 查找是否存在 from→to、颜色、方向匹配的边
static bool hasEdge(const RowGraph &row, int from, int to,
                    int color, bool fromTop, bool toBottom)
{
    for (const GraphEdge &e : row.edges) {
        if (e.fromColumn == from && e.toColumn == to
            && e.colorIndex == color
            && e.fromTop == fromTop && e.toBottom == toBottom)
            return true;
    }
    return false;
}

} // namespace

// ══════════════════════════════════════════════════════════════════════
//  测试类
// ══════════════════════════════════════════════════════════════════════

class TestCommitGraphDelegate : public QObject
{
    Q_OBJECT

private slots:
    // ── buildGraph ──
    void testBuildGraph_emptyInput();
    void testBuildGraph_singleRootCommit();
    void testBuildGraph_linearChain();
    void testBuildGraph_branchAndMerge();
    void testBuildGraph_maxColumnsOutput();

    // ── laneColor ──
    void testLaneColor_basic();
    void testLaneColor_wrapAround();
    void testLaneColor_negativeIndex();

    // ── parseRefs ──
    void testParseRefs_empty();
    void testParseRefs_headArrow();       // HEAD -> main
    void testParseRefs_headOnly();        // HEAD (detached)
    void testParseRefs_tag();             // tag: v1.0.0
    void testParseRefs_localBranch();
    void testParseRefs_remoteBranch();
    void testParseRefs_mixedRefs();       // 混合多种引用

    // ── badgeColors ──
    void testBadgeColors_head();
    void testBadgeColors_localBranch();
    void testBadgeColors_remoteBranch();
    void testBadgeColors_tag();
    void testBadgeColors_unknownKind();
};

// ══════════════════════════════════════════════════════════════════════
//  buildGraph 测试
// ══════════════════════════════════════════════════════════════════════

void TestCommitGraphDelegate::testBuildGraph_emptyInput()
{
    int maxCol = 0;
    const QVector<RowGraph> rows = CommitGraphDelegate::buildGraph({}, &maxCol);

    QVERIFY(rows.isEmpty());
    QCOMPARE(maxCol, 1);  // 至少为 1
}

void TestCommitGraphDelegate::testBuildGraph_singleRootCommit()
{
    const QVector<GitService::CommitInfo> commits = {
        makeCommit(QStringLiteral("a"))
    };

    int maxCol = 0;
    const QVector<RowGraph> rows = CommitGraphDelegate::buildGraph(commits, &maxCol);

    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows[0].nodeColumn, 0);
    QCOMPARE(rows[0].nodeColorIndex, 0);
    QVERIFY(rows[0].edges.isEmpty());
    QCOMPARE(maxCol, 1);
}

void TestCommitGraphDelegate::testBuildGraph_linearChain()
{
    // B ─→ A    (B 的父提交是 A，git log 顺序 B → A)
    const QVector<GitService::CommitInfo> commits = {
        makeCommit(QStringLiteral("b"), {QStringLiteral("a")}),
        makeCommit(QStringLiteral("a"))
    };

    int maxCol = 0;
    const QVector<RowGraph> rows = CommitGraphDelegate::buildGraph(commits, &maxCol);

    QCOMPARE(rows.size(), 2);

    // ── B（第 0 行）──
    // B 无入边，有一条出边指向父提交 a（从节点到行底部）
    const RowGraph &r0 = rows[0];
    QCOMPARE(r0.nodeColumn, 0);
    QCOMPARE(r0.nodeColorIndex, 0);
    QVERIFY(hasEdge(r0, 0, 0, 0, false, true));   // 出边：节点 → 底部

    // ── A（第 1 行，根提交）──
    // A 有入边（B 的泳道延伸到 A），无出边
    const RowGraph &r1 = rows[1];
    QCOMPARE(r1.nodeColumn, 0);
    QCOMPARE(r1.nodeColorIndex, 0);
    QVERIFY(hasEdge(r1, 0, 0, 0, true, false));    // 入边：顶部 → 节点
    // 没有从节点出发到底部的边（根提交无父提交）
    QVERIFY(!hasEdge(r1, 0, 0, 0, false, true));
}

void TestCommitGraphDelegate::testBuildGraph_branchAndMerge()
{
    // git log 顺序（最新在前）：
    //   D  Merge  "d"  parents=["b","c"]
    //   C         "c"  parents=["a"]
    //   B         "b"  parents=["a"]
    //   A         "a"  parents=[]
    //
    // 图谱示意（泳道）：
    //   ─ D ─┬───    col 0
    //        └─┐
    //   ─ C ──┼──    col 1
    //   ─ B ──┼──    col 0 → col 1
    //   ─ A ──┘     col 1

    const QVector<GitService::CommitInfo> commits = {
        makeCommit(QStringLiteral("d"), {QStringLiteral("b"), QStringLiteral("c")}),
        makeCommit(QStringLiteral("c"), {QStringLiteral("a")}),
        makeCommit(QStringLiteral("b"), {QStringLiteral("a")}),
        makeCommit(QStringLiteral("a"))
    };

    int maxCol = 0;
    const QVector<RowGraph> rows = CommitGraphDelegate::buildGraph(commits, &maxCol);

    QCOMPARE(rows.size(), 4);

    // ── D：合并提交，位于列 0，颜色 0，指向两个父提交 ──
    const RowGraph &rD = rows[0];
    QCOMPARE(rD.nodeColumn, 0);
    QCOMPARE(rD.nodeColorIndex, 0);

    // D 有出边：分别指向 c 所在泳道（col 1）和 b 所在泳道（col 0）
    // 第 1 个父提交 b → lane 0，第 2 个父提交 c → alloc 新 lane 1
    bool foundBEdge = false, foundCEdge = false;
    for (const GraphEdge &e : rD.edges) {
        if (e.fromColumn == 0 && !e.fromTop) {   // 从节点出发
            if (e.toColumn == 0 && e.toBottom) foundBEdge = true;
            if (e.toColumn == 1 && e.toBottom) foundCEdge = true;
        }
    }
    QVERIFY(foundBEdge);
    QVERIFY(foundCEdge);

    // ── C：在第 1 列，有入边（D 指向它的那条） ──
    const RowGraph &rC = rows[1];
    QCOMPARE(rC.nodeColumn, 1);
    bool cHasIncoming = false;
    for (const GraphEdge &e : rC.edges) {
        if (e.toColumn == 1 && e.fromTop && !e.toBottom)
            cHasIncoming = true;
    }
    QVERIFY(cHasIncoming);

    // ── B：在第 0 列 ──
    const RowGraph &rB = rows[2];
    QCOMPARE(rB.nodeColumn, 0);

    // ── A：根提交，位于（最终）第 1 列，颜色继承 ──
    const RowGraph &rA = rows[3];
    QCOMPARE(rA.nodeColumn, 1);

    // maxCol 应该 ≥ 2（至少两列）
    QVERIFY(maxCol >= 2);
}

void TestCommitGraphDelegate::testBuildGraph_maxColumnsOutput()
{
    const QVector<GitService::CommitInfo> commits = {
        makeCommit(QStringLiteral("b"), {QStringLiteral("a")}),
        makeCommit(QStringLiteral("a"))
    };

    int maxCol = 0;
    CommitGraphDelegate::buildGraph(commits, &maxCol);
    QVERIFY(maxCol >= 1);

    // nullptr 不崩
    CommitGraphDelegate::buildGraph(commits, nullptr);
}

// ══════════════════════════════════════════════════════════════════════
//  laneColor 测试
// ══════════════════════════════════════════════════════════════════════

void TestCommitGraphDelegate::testLaneColor_basic()
{
    // 第 0 种颜色应为调色板第一项 #2f6fed
    QCOMPARE(CommitGraphDelegate::laneColor(0), QColor("#2f6fed"));
    QCOMPARE(CommitGraphDelegate::laneColor(1), QColor("#16a34a"));
}

void TestCommitGraphDelegate::testLaneColor_wrapAround()
{
    // 调色板共 10 种颜色（索引 0-9），10 应回绕到 0。
    QCOMPARE(CommitGraphDelegate::laneColor(10), CommitGraphDelegate::laneColor(0));
    QCOMPARE(CommitGraphDelegate::laneColor(11), CommitGraphDelegate::laneColor(1));
}

void TestCommitGraphDelegate::testLaneColor_negativeIndex()
{
    // 负索引应视为 0
    QCOMPARE(CommitGraphDelegate::laneColor(-1), CommitGraphDelegate::laneColor(0));
    QCOMPARE(CommitGraphDelegate::laneColor(-5), CommitGraphDelegate::laneColor(0));
}

// ══════════════════════════════════════════════════════════════════════
//  parseRefs 测试
// ══════════════════════════════════════════════════════════════════════

void TestCommitGraphDelegate::testParseRefs_empty()
{
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs({});
    QVERIFY(badges.isEmpty());

    const QVector<RefBadge> badges2 = CommitGraphDelegate::parseRefs(
        {QString(), QStringLiteral("  ")});
    QVERIFY(badges2.isEmpty());
}

void TestCommitGraphDelegate::testParseRefs_headArrow()
{
    // "HEAD -> main" → kind=0（当前分支），text="main"
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(
        {QStringLiteral("HEAD -> main")});

    QCOMPARE(badges.size(), 1);
    QCOMPARE(badges[0].kind, 0);
    QCOMPARE(badges[0].text, QStringLiteral("main"));
}

void TestCommitGraphDelegate::testParseRefs_headOnly()
{
    // detached HEAD 状态："HEAD" → kind=0, text="HEAD"
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(
        {QStringLiteral("HEAD")});

    QCOMPARE(badges.size(), 1);
    QCOMPARE(badges[0].kind, 0);
    QCOMPARE(badges[0].text, QStringLiteral("HEAD"));
}

void TestCommitGraphDelegate::testParseRefs_tag()
{
    // "tag: v1.0.0" → kind=3（标签），text="v1.0.0"
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(
        {QStringLiteral("tag: v1.0.0")});

    QCOMPARE(badges.size(), 1);
    QCOMPARE(badges[0].kind, 3);
    QCOMPARE(badges[0].text, QStringLiteral("v1.0.0"));
}

void TestCommitGraphDelegate::testParseRefs_localBranch()
{
    // 纯分支名（无前缀）→ kind=1（本地分支）
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(
        {QStringLiteral("feature-login")});

    QCOMPARE(badges.size(), 1);
    QCOMPARE(badges[0].kind, 1);
    QCOMPARE(badges[0].text, QStringLiteral("feature-login"));
}

void TestCommitGraphDelegate::testParseRefs_remoteBranch()
{
    // "origin/main" → kind=2（远程分支）
    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(
        {QStringLiteral("origin/main")});

    QCOMPARE(badges.size(), 1);
    QCOMPARE(badges[0].kind, 2);
    QCOMPARE(badges[0].text, QStringLiteral("origin/main"));
}

void TestCommitGraphDelegate::testParseRefs_mixedRefs()
{
    // 模拟一个提交同时有 HEAD 指向、标签和远程分支
    const QStringList refs = {
        QStringLiteral("HEAD -> main"),
        QStringLiteral("tag: v2.0.0"),
        QStringLiteral("origin/main"),
        QStringLiteral("origin/develop")
    };

    const QVector<RefBadge> badges = CommitGraphDelegate::parseRefs(refs);

    QCOMPARE(badges.size(), 4);
    QCOMPARE(badges[0].kind, 0);  // HEAD -> main
    QCOMPARE(badges[0].text, QStringLiteral("main"));
    QCOMPARE(badges[1].kind, 3);  // tag
    QCOMPARE(badges[1].text, QStringLiteral("v2.0.0"));
    QCOMPARE(badges[2].kind, 2);  // origin/main
    QCOMPARE(badges[3].kind, 2);  // origin/develop
}

// ══════════════════════════════════════════════════════════════════════
//  badgeColors 测试
// ══════════════════════════════════════════════════════════════════════

void TestCommitGraphDelegate::testBadgeColors_head()
{
    QColor bg, fg;
    CommitGraphDelegate::badgeColors(0, &bg, &fg);

    // HEAD/当前分支：蓝色背景，白色前景
    QCOMPARE(bg, QColor("#2f6fed"));
    QCOMPARE(fg, QColor("#ffffff"));
}

void TestCommitGraphDelegate::testBadgeColors_localBranch()
{
    QColor bg, fg;
    CommitGraphDelegate::badgeColors(1, &bg, &fg);

    // 本地分支：浅蓝背景，蓝色前景
    QCOMPARE(bg, QColor("#e5edfd"));
    QCOMPARE(fg, QColor("#2f6fed"));
}

void TestCommitGraphDelegate::testBadgeColors_remoteBranch()
{
    QColor bg, fg;
    CommitGraphDelegate::badgeColors(2, &bg, &fg);

    // 远程分支：浅绿背景，绿色前景
    QCOMPARE(bg, QColor("#e8f5ec"));
    QCOMPARE(fg, QColor("#16a34a"));
}

void TestCommitGraphDelegate::testBadgeColors_tag()
{
    QColor bg, fg;
    CommitGraphDelegate::badgeColors(3, &bg, &fg);

    // 标签：浅橙背景，橙色前景
    QCOMPARE(bg, QColor("#fdf0e0"));
    QCOMPARE(fg, QColor("#d97706"));
}

void TestCommitGraphDelegate::testBadgeColors_unknownKind()
{
    QColor bg, fg;
    // kind=99 等未知类型 → 默认灰
    CommitGraphDelegate::badgeColors(99, &bg, &fg);
    QCOMPARE(bg, QColor("#eef1f5"));
    QCOMPARE(fg, QColor("#4b5563"));

    // 负数也应走 default
    CommitGraphDelegate::badgeColors(-1, &bg, &fg);
    QCOMPARE(bg, QColor("#eef1f5"));
    QCOMPARE(fg, QColor("#4b5563"));
}

QTEST_MAIN(TestCommitGraphDelegate)
#include "test_commit_graph_delegate.moc"
