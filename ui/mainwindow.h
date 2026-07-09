#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class QAction;
class QLabel;
class QListWidgetItem;
class QPushButton;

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

    void setupPrototypeData();
    void setupConnections();
    void setupStatusBar();
    void populateHistoryView();
    void switchToWelcomeState();
    void switchToRepositoryState(const QString &repoPath, const QString &branchName);
    void showHistoryView();
    void showFilePreview(const QString &fileName);
    void refreshFileList();
    void refreshCommitPanelState();
    void refreshStatusBar(const QString &operationState = QString());
    void openRepositoryPrototype();
    void cloneRepositoryPrototype();
    void openBranchDialog();
    void openAiSettingsDialog();
    void openPreferencesDialog();
    void openHelpDialog();
    void openRemoteMenu();
    void refreshWorkspaceStatusPrototype();
    void addRemotePrototype();
    void removeRemotePrototype();
    bool bindRemoteBranchPrototype();
    bool ensureRemoteBranchBinding();
    void toggleFileSelection(QListWidgetItem *item);
    QString formatFileEntryText(const FileEntry &entry) const;
    int findFileIndexByName(const QString &fileName) const;
    int selectedModifiedCount() const;
    int changedFileCount() const;

    Ui::MainWindow *ui;
    QList<FileEntry> m_files;
    QString m_currentBranch;
    QString m_currentRepoPath;
    QString m_operationState;
    QString m_boundRemoteBranch;
    QStringList m_remoteNames;
    QStringList m_remoteBranches;
    bool m_hasUpstreamBinding;
    QAction *m_remoteAction;
    QPushButton *m_refreshButton;
    QLabel *m_branchLabel;
    QLabel *m_repoLabel;
    QLabel *m_statsLabel;
    QLabel *m_operationLabel;
};
#endif // MAINWINDOW_H
