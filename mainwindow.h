#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QIcon>
#include <QMainWindow>
#include <QVector>

#include "gitservice.h"

class QAction;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTimer;
class QTreeWidgetItem;
class QWindow;
class DecoBg;
class LightButton;
class NavButton;
class CommitGraphDelegate;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    // ── My UI types ──
    enum class FileState {
        Modified,
        Untracked,
        Clean
    };

    struct FileEntry {
        QString name;
        FileState state;
        bool selectable;
        bool selected;
        QString preview;
    };

    // ── My UI setup ──
    void setupPrototypeData();
    void setupCustomToolbar();
    // 为顶部工具条按钮动态绘制线描图标（不依赖外部图片资源）。
    QIcon makeToolbarIcon(const QString &name, const QColor &color) const;
    void setupLightIndicator();
    void setupWelcomeContent();
    void setupWorkspaceHeader();
    void setupDecoBackground();
    void populateHistoryView();
    void switchToWelcomeState();
    void switchToRepositoryState(const QString &repoPath, const QString &branchName);
    // 欢迎页时把窗口收缩到刚好容纳卡片；进入工作区时恢复标准尺寸。
    void adjustWindowForPage(int index);
    void showHistoryView();
    void showFilePreview(const QString &fileName);
    void refreshFileList();
    void refreshCommitPanelState();
    void openBranchDialog();
    void openAiSettingsDialog();
    void openBackgroundDialog();
    void openHelpDialog();
    void openRemoteMenu();
    void refreshWorkspaceStatusPrototype();
    void addRemotePrototype();
    void removeRemotePrototype();
    bool bindRemoteBranchPrototype();
    bool ensureRemoteBranchBinding();
    void toggleFileSelection(QListWidgetItem *item);
    QIcon makeStatusIcon(FileState state, bool selected) const;
    QIcon makeGitStatusIcon(const GitService::FileStatus &status) const;
    void refreshHistoryView();
    QString formatFileEntryText(const FileEntry &entry) const;
    int findFileIndexByName(const QString &fileName) const;
    int selectedModifiedCount() const;
    int changedFileCount() const;

    // ── Teammate's Git methods ──
    void setupConnections();
    void setupStatusBar();
    void refreshStatusBar(const QString &operationState = QString());
    void openRepositoryPrototype();
    void cloneRepositoryPrototype();
    void initRepository();
    void refreshFileTree();
    void onRefreshFileStatus();
    void onCommit();
    void onApplicationFocusChanged(QWindow *focusWindow);
    void onTreeItemClicked(QTreeWidgetItem *item);
    void onTreeItemContextMenuRequested(const QPoint &pos);
    void onCommitDoubleClicked(QTreeWidgetItem *item);
    void onStashAction();
    void saveRecentRepo(const QString &path);
    void loadRecentRepos();
    void refreshGraphView();
    void showBusyIndicator(const QString &message);
    void hideBusyIndicator();
    bool isChangedOnlyFilter() const;
    QString searchKeyword() const;
    QString describeStatus(const GitService::FileStatus &status) const;
    QString summarizeAggregatedStatus(const QVector<GitService::FileStatus> &statuses) const;

    // ── New UI: header bar / sidebar nav / toolbar helpers ──
    void setupHeaderBar();
    void updateHeaderInfo();
    void openPullRequestPage();
    void showUndoMenu();
    void runAiReview();
    void onSemanticDiff();
    void showTagsDialog();
    void showSubmoduleInfo();

    // ── merge2.0: Diff preview + commit history ──
    void onCloseDiffView();
    void showFileDiff(const QString &filePath);
    QString formatDiffAsHtml(const QString &diffText) const;
    QString formatConflictAsHtml(const QString &content) const;
    void loadCommitHistory();
    void onRefreshHistory();
    void onHistoryContextMenu(const QPoint &pos);

    // ── Shared members ──
    Ui::MainWindow *ui;
    QString m_currentBranch;
    QString m_currentRepoPath;
    QString m_operationState;
    QAction *m_remoteAction;
    QPushButton *m_refreshButton;
    QLabel *m_repoLabel;
    QLabel *m_statsLabel;
    QLabel *m_operationLabel;

    // ── My UI members ──
    QList<FileEntry> m_files;
    QString m_boundRemoteBranch;
    QStringList m_remoteNames;
    QStringList m_remoteBranches;
    bool m_hasUpstreamBinding;
    NavButton *m_navBtnBranch;
    NavButton *m_navBtnPush;
    NavButton *m_navBtnFetch;
    NavButton *m_navBtnPull;
    NavButton *m_navBtnRemote;
    LightButton *m_lightIndicator;
    LightButton *m_welcomeLight;
    DecoBg *m_decoBg;
    QWidget *m_workspaceHeader;
    QLabel *m_headerBranchBadge;
    QLabel *m_headerRepoPath;
    QLabel *m_headerStats;
    QLabel *m_branchLabel;

    // ── Teammate's members ──
    QTimer *m_debounceTimer;
    QVector<GitService::FileStatus> m_cachedStatus;

    // ── Undo / redo 状态 ──
    QString m_preUndoHeadHash;

    // ── Recent repos & graph ──
    QListWidget *m_recentRepoList;
    QPlainTextEdit *m_graphView;
    QProgressBar *m_progressBar;
    CommitGraphDelegate *m_commitGraphDelegate;
};
#endif // MAINWINDOW_H