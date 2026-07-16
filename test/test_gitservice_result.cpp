#include <QtTest>

#include "gitservice.h"

// ══════════════════════════════════════════════════════════════════════
//  测试 GitService::Result::toString()  的格式化逻辑
// ══════════════════════════════════════════════════════════════════════

class TestGitServiceResult : public QObject
{
    Q_OBJECT

private slots:
    void testSuccess_noOutput();
    void testSuccess_withOutput();
    void testFailure_noOutput();
    void testFailure_withStderr();
    void testFailure_withStdoutOnly();
    void testTrimmedOutput();
};

void TestGitServiceResult::testSuccess_noOutput()
{
    GitService::Result r;
    r.success = true;

    const QString text = r.toString();
    QCOMPARE(text, QStringLiteral("执行成功"));
}

void TestGitServiceResult::testSuccess_withOutput()
{
    GitService::Result r;
    r.success = true;
    r.standardOutput = QStringLiteral("  On branch main\n  nothing to commit\n");

    const QString text = r.toString();
    QVERIFY(text.startsWith(QStringLiteral("执行成功")));
    // trimmed() 只去首尾空白，中间的内容应完整保留
    QVERIFY(text.contains(QStringLiteral("On branch main")));
    QVERIFY(text.contains(QStringLiteral("nothing to commit")));
    QVERIFY(!text.startsWith(QChar::Space));  // 首尾空白已被去掉
    QVERIFY(!text.endsWith(QChar::Space));
}

void TestGitServiceResult::testFailure_noOutput()
{
    GitService::Result r;
    r.success = false;

    const QString text = r.toString();
    QCOMPARE(text, QStringLiteral("执行失败"));
}

void TestGitServiceResult::testFailure_withStderr()
{
    GitService::Result r;
    r.success = false;
    r.standardError = QStringLiteral("fatal: not a git repository");

    const QString text = r.toString();
    QVERIFY(text.startsWith(QStringLiteral("执行失败")));
    QVERIFY(text.contains(QStringLiteral("fatal: not a git repository")));
}

void TestGitServiceResult::testFailure_withStdoutOnly()
{
    GitService::Result r;
    r.success = false;
    r.standardOutput = QStringLiteral("usage: git log [<options>] [<revision-range>] [[--] <path>...]");
    // standardError 为空 → 退而使用 standardOutput

    const QString text = r.toString();
    QVERIFY(text.startsWith(QStringLiteral("执行失败")));
    QVERIFY(text.contains(QStringLiteral("usage:")));
}

void TestGitServiceResult::testTrimmedOutput()
{
    GitService::Result r;
    r.success = true;
    r.standardOutput = QStringLiteral("\n\n\n");

    const QString text = r.toString();
    QCOMPARE(text, QStringLiteral("执行成功"));  // 全空白 → 不加后缀
}

QTEST_MAIN(TestGitServiceResult)
#include "test_gitservice_result.moc"
