#include <QtTest>

#include "gitservice.h"

// ══════════════════════════════════════════════════════════════════════
//  测试 GitService 的纯解析函数（不依赖实际 git 执行）
// ══════════════════════════════════════════════════════════════════════

class TestGitServiceParse : public QObject
{
    Q_OBJECT

private slots:
    // ── parseFileStatus（git status --porcelain=v1） ──
    void testParseFileStatus_empty();
    void testParseFileStatus_nullFiles();
    void testParseFileStatus_modified();
    void testParseFileStatus_added();
    void testParseFileStatus_deleted();
    void testParseFileStatus_untracked();
    void testParseFileStatus_renamed();
    void testParseFileStatus_mixedStatuses();
    void testParseFileStatus_shortLine();

    // ── parseRemotes（git remote -v） ──
    void testParseRemotes_empty();
    void testParseRemotes_nullRemotes();
    void testParseRemotes_singleRemote();
    void testParseRemotes_multipleRemotes();
    void testParseRemotes_fetchAndPush();
    void testParseRemotes_pushOnlyUrl();

    // ── parseBranches（git branch -a） ──
    void testParseBranches_empty();
    void testParseBranches_nullBranches();
    void testParseBranches_localBranch();
    void testParseBranches_currentBranch();
    void testParseBranches_remoteBranch();
    void testParseBranches_skipSymbolicRef();
    void testParseBranches_mixedLocalAndRemote();

    // ── parseCommitLog（git log --pretty=format:...） ──
    void testParseCommitLog_empty();
    void testParseCommitLog_nullCommits();
    void testParseCommitLog_singleCommit();
    void testParseCommitLog_multipleCommits();
    void testParseCommitLog_mergeCommit();
    void testParseCommitLog_withRefs();
    void testParseCommitLog_withFullBody();
    void testParseCommitLog_tooFewFields();
};

// ══════════════════════════════════════════════════════════════════════
//  parseFileStatus 测试
// ══════════════════════════════════════════════════════════════════════

void TestGitServiceParse::testParseFileStatus_empty()
{
    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(QString(), &files);
    QVERIFY(files.isEmpty());
}

void TestGitServiceParse::testParseFileStatus_nullFiles()
{
    // 传入 nullptr 不应崩溃
    GitService::parseFileStatus(QStringLiteral(" M file.cpp"), nullptr);
}

void TestGitServiceParse::testParseFileStatus_modified()
{
    // " M" = 未暂存的修改（工作区）
    const QString input = QStringLiteral(" M src/main.cpp");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 1);
    QCOMPARE(files[0].path, QStringLiteral("src/main.cpp"));
    QCOMPARE(files[0].xStatus, QChar(' '));   // 索引区无变化
    QCOMPARE(files[0].yStatus, QChar('M'));   // 工作区有修改
}

void TestGitServiceParse::testParseFileStatus_added()
{
    // "A " = 已暂存的新文件
    const QString input = QStringLiteral("A  src/newfile.cpp");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 1);
    QCOMPARE(files[0].path, QStringLiteral("src/newfile.cpp"));
    QCOMPARE(files[0].xStatus, QChar('A'));
    QCOMPARE(files[0].yStatus, QChar(' '));
}

void TestGitServiceParse::testParseFileStatus_deleted()
{
    // " D" = 工作区删除（索引区未变）
    const QString input = QStringLiteral(" D old_file.txt");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 1);
    QCOMPARE(files[0].path, QStringLiteral("old_file.txt"));
    QCOMPARE(files[0].xStatus, QChar(' '));
    QCOMPARE(files[0].yStatus, QChar('D'));
}

void TestGitServiceParse::testParseFileStatus_untracked()
{
    // "??" = 未跟踪文件
    const QString input = QStringLiteral("?? untracked.log");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 1);
    QCOMPARE(files[0].path, QStringLiteral("untracked.log"));
    QCOMPARE(files[0].xStatus, QChar('?'));
    QCOMPARE(files[0].yStatus, QChar('?'));
}

void TestGitServiceParse::testParseFileStatus_renamed()
{
    // "R " 重命名：格式 "R  new_path -> old_path"  ... 实际上 porcelain 输出
    // 是 "R  old -> new"，xStatus='R', path 取 -> 之后的部分
    const QString input = QStringLiteral("R  old_name.cpp -> new_name.cpp");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 1);
    // 重命名后取新文件名
    QCOMPARE(files[0].path, QStringLiteral("new_name.cpp"));
    QCOMPARE(files[0].xStatus, QChar('R'));
    QCOMPARE(files[0].yStatus, QChar(' '));
}

void TestGitServiceParse::testParseFileStatus_mixedStatuses()
{
    // 模拟多行输出
    const QString input = QStringLiteral(
        "M  staged_modified.cpp\n"
        " M unstaged_modified.cpp\n"
        "?? new_file.txt\n"
        "D  deleted.cpp\n"
        "A  added.cpp\n");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 5);
    // 验证不同类型的文件都被正确解析
    QCOMPARE(files[0].path, QStringLiteral("staged_modified.cpp"));
    QCOMPARE(files[0].xStatus, QChar('M'));
    QCOMPARE(files[1].path, QStringLiteral("unstaged_modified.cpp"));
    QCOMPARE(files[1].yStatus, QChar('M'));
    QCOMPARE(files[2].xStatus, QChar('?'));
    QCOMPARE(files[2].yStatus, QChar('?'));
}

void TestGitServiceParse::testParseFileStatus_shortLine()
{
    // 行太短（< 3 字符）→ 跳过
    const QString input = QStringLiteral(
        "M  valid.cpp\n"
        "X\n"              // 太短，跳过
        "?? another.txt\n");

    QVector<GitService::FileStatus> files;
    GitService::parseFileStatus(input, &files);

    QCOMPARE(files.size(), 2);
}

// ══════════════════════════════════════════════════════════════════════
//  parseRemotes 测试
// ══════════════════════════════════════════════════════════════════════

void TestGitServiceParse::testParseRemotes_empty()
{
    QVector<GitService::RemoteInfo> remotes;
    GitService::parseRemotes(QString(), &remotes);
    QVERIFY(remotes.isEmpty());
}

void TestGitServiceParse::testParseRemotes_nullRemotes()
{
    GitService::parseRemotes(QStringLiteral("origin\thttps://example.com (fetch)"), nullptr);
}

void TestGitServiceParse::testParseRemotes_singleRemote()
{
    const QString input = QStringLiteral(
        "origin\thttps://github.com/user/repo.git (fetch)\n"
        "origin\thttps://github.com/user/repo.git (push)\n");

    QVector<GitService::RemoteInfo> remotes;
    GitService::parseRemotes(input, &remotes);

    QCOMPARE(remotes.size(), 1);
    QCOMPARE(remotes[0].name, QStringLiteral("origin"));
    QCOMPARE(remotes[0].fetchUrl, QStringLiteral("https://github.com/user/repo.git"));
    QCOMPARE(remotes[0].pushUrl, QStringLiteral("https://github.com/user/repo.git"));
}

void TestGitServiceParse::testParseRemotes_multipleRemotes()
{
    const QString input = QStringLiteral(
        "origin\thttps://github.com/user/repo.git (fetch)\n"
        "origin\thttps://github.com/user/repo.git (push)\n"
        "upstream\thttps://github.com/original/repo.git (fetch)\n"
        "upstream\thttps://github.com/original/repo.git (push)\n");

    QVector<GitService::RemoteInfo> remotes;
    GitService::parseRemotes(input, &remotes);

    QCOMPARE(remotes.size(), 2);
    // origin
    QCOMPARE(remotes[0].name, QStringLiteral("origin"));
    // upstream
    QCOMPARE(remotes[1].name, QStringLiteral("upstream"));
    QCOMPARE(remotes[1].fetchUrl, QStringLiteral("https://github.com/original/repo.git"));
}

void TestGitServiceParse::testParseRemotes_fetchAndPush()
{
    // fetch 和 push URL 不同
    const QString input = QStringLiteral(
        "origin\thttps://github.com/user/repo.git (fetch)\n"
        "origin\tgit@github.com:user/repo.git (push)\n");

    QVector<GitService::RemoteInfo> remotes;
    GitService::parseRemotes(input, &remotes);

    QCOMPARE(remotes.size(), 1);
    QCOMPARE(remotes[0].name, QStringLiteral("origin"));
    QCOMPARE(remotes[0].fetchUrl, QStringLiteral("https://github.com/user/repo.git"));
    QCOMPARE(remotes[0].pushUrl, QStringLiteral("git@github.com:user/repo.git"));
}

void TestGitServiceParse::testParseRemotes_pushOnlyUrl()
{
    // 只有 push URL（实际中很少见，但应能处理）
    const QString input = QStringLiteral(
        "deploy\tssh://server/repo.git (push)\n");

    QVector<GitService::RemoteInfo> remotes;
    GitService::parseRemotes(input, &remotes);

    QCOMPARE(remotes.size(), 1);
    QCOMPARE(remotes[0].name, QStringLiteral("deploy"));
    QVERIFY(remotes[0].fetchUrl.isEmpty());
    QCOMPARE(remotes[0].pushUrl, QStringLiteral("ssh://server/repo.git"));
}

// ══════════════════════════════════════════════════════════════════════
//  parseBranches 测试
// ══════════════════════════════════════════════════════════════════════

void TestGitServiceParse::testParseBranches_empty()
{
    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(QString(), &branches);
    QVERIFY(branches.isEmpty());
}

void TestGitServiceParse::testParseBranches_nullBranches()
{
    GitService::parseBranches(QStringLiteral("* main\n  feature"), nullptr);
}

void TestGitServiceParse::testParseBranches_localBranch()
{
    const QString input = QStringLiteral("  feature-login");

    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(input, &branches);

    QCOMPARE(branches.size(), 1);
    QCOMPARE(branches[0].name, QStringLiteral("feature-login"));
    QVERIFY(!branches[0].isCurrent);
    QVERIFY(!branches[0].isRemote);
}

void TestGitServiceParse::testParseBranches_currentBranch()
{
    // * 开头 = 当前分支
    const QString input = QStringLiteral("* main");

    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(input, &branches);

    QCOMPARE(branches.size(), 1);
    QCOMPARE(branches[0].name, QStringLiteral("main"));
    QVERIFY(branches[0].isCurrent);
    QVERIFY(!branches[0].isRemote);
}

void TestGitServiceParse::testParseBranches_remoteBranch()
{
    const QString input = QStringLiteral("  remotes/origin/main");

    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(input, &branches);

    QCOMPARE(branches.size(), 1);
    QCOMPARE(branches[0].name, QStringLiteral("origin/main"));
    QVERIFY(branches[0].isRemote);
    QVERIFY(!branches[0].isCurrent);
}

void TestGitServiceParse::testParseBranches_skipSymbolicRef()
{
    // "remotes/origin/HEAD -> origin/main" 应被跳过
    const QString input = QStringLiteral(
        "* main\n"
        "  feature\n"
        "  remotes/origin/HEAD -> origin/main\n"
        "  remotes/origin/main\n");

    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(input, &branches);

    // 应只有 3 条（跳过了符号引用行）
    QCOMPARE(branches.size(), 3);
    QCOMPARE(branches[0].name, QStringLiteral("main"));
    QVERIFY(branches[0].isCurrent);
    QCOMPARE(branches[1].name, QStringLiteral("feature"));
    QCOMPARE(branches[2].name, QStringLiteral("origin/main"));
    QVERIFY(branches[2].isRemote);
}

void TestGitServiceParse::testParseBranches_mixedLocalAndRemote()
{
    const QString input = QStringLiteral(
        "* main\n"
        "  develop\n"
        "  remotes/origin/main\n"
        "  remotes/origin/develop\n"
        "  remotes/origin/feature-x\n");

    QVector<GitService::BranchInfo> branches;
    GitService::parseBranches(input, &branches);

    QCOMPARE(branches.size(), 5);

    // 本地分支
    QCOMPARE(branches[0].name, QStringLiteral("main"));
    QVERIFY(branches[0].isCurrent);
    QVERIFY(!branches[0].isRemote);

    QCOMPARE(branches[1].name, QStringLiteral("develop"));
    QVERIFY(!branches[1].isCurrent);
    QVERIFY(!branches[1].isRemote);

    // 远程分支
    QCOMPARE(branches[2].name, QStringLiteral("origin/main"));
    QVERIFY(branches[2].isRemote);

    QCOMPARE(branches[4].name, QStringLiteral("origin/feature-x"));
    QVERIFY(branches[4].isRemote);
}

// ══════════════════════════════════════════════════════════════════════
//  parseCommitLog 测试
// ══════════════════════════════════════════════════════════════════════

// 辅助：构造带特殊分隔符的 git log 输出
// 字段顺序：hash \x1f shortHash \x1f author \x1f email \x1f date
//           \x1f relativeDate \x1f parents \x1f refs \x1f message \x1f body
// 提交间用 \x1e 分隔

static const QString kSep = QStringLiteral("\x1f");
static const QString kCommitSep = QStringLiteral("\x1e");

void TestGitServiceParse::testParseCommitLog_empty()
{
    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(QString(), &commits);
    QVERIFY(commits.isEmpty());
}

void TestGitServiceParse::testParseCommitLog_nullCommits()
{
    GitService::parseCommitLog(QStringLiteral("abc\x1fabc1234\x1fuser\x1f..."), nullptr);
}

void TestGitServiceParse::testParseCommitLog_singleCommit()
{
    // hash, shortHash, author, email, date, relativeDate, parents, refs, message, body
    const QString output =
        QStringLiteral("abc123def456abc123def456abc123def456abc123") + kSep
        + QStringLiteral("abc123d") + kSep
        + QStringLiteral("Alice") + kSep
        + QStringLiteral("alice@example.com") + kSep
        + QStringLiteral("2025-06-15 10:30:00 +0800") + kSep
        + QStringLiteral("2 天前") + kSep
        + QString() + kSep   // no parents
        + QString() + kSep   // no refs
        + QStringLiteral("feat: add login page") + kSep
        + QString();         // no body

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 1);
    const auto &c = commits[0];
    QCOMPARE(c.shortHash, QStringLiteral("abc123d"));
    QCOMPARE(c.author, QStringLiteral("Alice"));
    QCOMPARE(c.email, QStringLiteral("alice@example.com"));
    QCOMPARE(c.date, QStringLiteral("2025-06-15 10:30:00 +0800"));
    QCOMPARE(c.relativeDate, QStringLiteral("2 天前"));
    QVERIFY(c.parents.isEmpty());
    QVERIFY(c.refs.isEmpty());
    QCOMPARE(c.message, QStringLiteral("feat: add login page"));
    QCOMPARE(c.fullMessage, QStringLiteral("feat: add login page"));
}

void TestGitServiceParse::testParseCommitLog_multipleCommits()
{
    const QString output =
        // commit 1
        QStringLiteral("hash1") + kSep + QStringLiteral("hash1s") + kSep
        + QStringLiteral("Bob") + kSep + QStringLiteral("bob@ex.com") + kSep
        + QStringLiteral("2025-06-16") + kSep + QStringLiteral("1 天前") + kSep
        + QString() + kSep + QString() + kSep
        + QStringLiteral("fix: bug") + kSep + QString()
        + kCommitSep
        // commit 2
        + QStringLiteral("hash2") + kSep + QStringLiteral("hash2s") + kSep
        + QStringLiteral("Carol") + kSep + QStringLiteral("carol@ex.com") + kSep
        + QStringLiteral("2025-06-17") + kSep + QStringLiteral("1 小时前") + kSep
        + QString() + kSep + QString() + kSep
        + QStringLiteral("feat: new feature") + kSep + QString();

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 2);
    QCOMPARE(commits[0].shortHash, QStringLiteral("hash1s"));
    QCOMPARE(commits[0].author, QStringLiteral("Bob"));
    QCOMPARE(commits[0].message, QStringLiteral("fix: bug"));
    QCOMPARE(commits[1].shortHash, QStringLiteral("hash2s"));
    QCOMPARE(commits[1].author, QStringLiteral("Carol"));
    QCOMPARE(commits[1].message, QStringLiteral("feat: new feature"));
}

void TestGitServiceParse::testParseCommitLog_mergeCommit()
{
    // 合并提交有多个父提交
    const QString output =
        QStringLiteral("mergeHash") + kSep + QStringLiteral("mrgHash") + kSep
        + QStringLiteral("Dave") + kSep + QStringLiteral("dave@ex.com") + kSep
        + QStringLiteral("2025-07-01") + kSep + QStringLiteral("2 周前") + kSep
        + QStringLiteral("parentA parentB") + kSep  // 两个父提交
        + QString() + kSep
        + QStringLiteral("Merge branch 'feature'") + kSep + QString();

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 1);
    QCOMPARE(commits[0].parents.size(), 2);
    QCOMPARE(commits[0].parents[0], QStringLiteral("parentA"));
    QCOMPARE(commits[0].parents[1], QStringLiteral("parentB"));
    QCOMPARE(commits[0].message, QStringLiteral("Merge branch 'feature'"));
}

void TestGitServiceParse::testParseCommitLog_withRefs()
{
    // 带引用装饰（如标签和分支）
    const QString output =
        QStringLiteral("tagHash") + kSep + QStringLiteral("tagHash") + kSep
        + QStringLiteral("Eve") + kSep + QStringLiteral("eve@ex.com") + kSep
        + QStringLiteral("2025-07-10") + kSep + QStringLiteral("7 天前") + kSep
        + QString() + kSep
        + QStringLiteral("tag: v1.0.0, HEAD -> main, origin/main") + kSep
        + QStringLiteral("Release v1.0.0") + kSep + QString();

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 1);
    QCOMPARE(commits[0].refs.size(), 3);
    QCOMPARE(commits[0].refs[0], QStringLiteral("tag: v1.0.0"));
    QCOMPARE(commits[0].refs[1], QStringLiteral("HEAD -> main"));
    QCOMPARE(commits[0].refs[2], QStringLiteral("origin/main"));
}

void TestGitServiceParse::testParseCommitLog_withFullBody()
{
    // 带有完整提交正文（多行 body）
    const QString output =
        QStringLiteral("bodyHash") + kSep + QStringLiteral("bdyHash") + kSep
        + QStringLiteral("Frank") + kSep + QStringLiteral("frank@ex.com") + kSep
        + QStringLiteral("2025-07-15") + kSep + QStringLiteral("2 天前") + kSep
        + QString() + kSep + QString() + kSep
        + QStringLiteral("refactor: clean up") + kSep
        + QStringLiteral("Detailed explanation.\n"
                         "More details on line 2.");

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 1);
    QCOMPARE(commits[0].message, QStringLiteral("refactor: clean up"));
    QVERIFY(commits[0].fullMessage.contains(
        QStringLiteral("Detailed explanation.")));
    QVERIFY(commits[0].fullMessage.contains(
        QStringLiteral("More details on line 2.")));
}

void TestGitServiceParse::testParseCommitLog_tooFewFields()
{
    // 字段数不足 9 → 跳过该提交块
    const QString output =
        QStringLiteral("hash") + kSep + QStringLiteral("short");  // 只有 2 个字段

    QVector<GitService::CommitInfo> commits;
    GitService::parseCommitLog(output, &commits);

    QCOMPARE(commits.size(), 0);
}

QTEST_MAIN(TestGitServiceParse)
#include "test_gitservice_parse.moc"
