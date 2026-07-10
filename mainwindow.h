#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "gitservice.h"

class QAction;
class QLabel;
class QPushButton;
class QTimer;
class QTreeWidgetItem;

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
    void setupConnections();
    void setupStatusBar();
    void refreshFileTree();
    void refreshStatusBar(const QString &operationState = QString());
    void openRepositoryPrototype();
    void initRepository();
    void cloneRepositoryPrototype();
    void onRefreshFileStatus();
    void onCommit();
    void onTreeItemClicked(QTreeWidgetItem *item);
    void onTreeItemContextMenuRequested(const QPoint &pos);
    void onCloseDiffView();
    // 应用焦点回到窗口时触发一次刷新（仅事件驱动，不使用轮询）。
    void onApplicationFocusChanged(QWindow *focusWindow);
    QString describeStatus(const GitService::FileStatus &status) const;
    QString summarizeAggregatedStatus(const QVector<GitService::FileStatus> &statuses) const;
    bool isChangedOnlyFilter() const;
    QString searchKeyword() const;
    void showFileDiff(const QString &filePath);
    QString formatDiffAsHtml(const QString &diffText) const;
    void loadCommitHistory();
    void onRefreshHistory();

    Ui::MainWindow *ui;
    QString m_currentRepoPath;
    QVector<GitService::FileStatus> m_cachedStatus;
    QString m_operationState;
    QString m_boundRemoteBranch;
    bool m_hasUpstreamBinding;
    QAction *m_remoteAction;
    QPushButton *m_refreshButton;
    QTimer *m_debounceTimer;
    QLabel *m_repoLabel;
    QLabel *m_statsLabel;
    QLabel *m_operationLabel;
};
#endif // MAINWINDOW_H
