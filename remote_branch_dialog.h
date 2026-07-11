#ifndef REMOTE_BRANCH_DIALOG_H
#define REMOTE_BRANCH_DIALOG_H

#include <QDialog>
#include <QMap>

#include "gitservice.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class RemoteBranchDialog;
}
QT_END_NAMESPACE

class QTreeWidgetItem;

class RemoteBranchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RemoteBranchDialog(const QString &repoPath,
                                const QString &title,
                                QWidget *parent = nullptr);
    ~RemoteBranchDialog();

    /// 返回 "remoteName/branchName" 格式的选中分支
    QString selectedRemoteBranch() const;

private slots:
    void onSearchTextChanged();
    void onTreeDoubleClicked(QTreeWidgetItem *item);
    void onOkClicked();

private:
    void refreshRemoteBranches();
    void applyFilter();

    Ui::RemoteBranchDialog *ui;
    QString m_repoPath;
    QMap<QString, QVector<GitService::BranchInfo>> m_remoteBranches;
};

#endif // REMOTE_BRANCH_DIALOG_H
