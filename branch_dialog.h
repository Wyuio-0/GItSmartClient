#ifndef BRANCH_DIALOG_H
#define BRANCH_DIALOG_H

#include <QDialog>
#include <QMap>

#include "gitservice.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class BranchDialog;
}
QT_END_NAMESPACE

class QTableWidgetItem;
class QTreeWidgetItem;

class BranchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BranchDialog(const QString &repoPath, QWidget *parent = nullptr);
    ~BranchDialog();

    QString selectedBranch() const;

private slots:
    void onComboViewChanged(int index);
    void onSearchTextChanged();
    void onAddBranchClicked();
    void onDeleteBranchClicked();
    void onSwitchBranchClicked();
    void onSetUpstreamClicked();
    void onCheckoutRemoteBranchClicked();
    void onLocalTableDoubleClicked(QTableWidgetItem *item);

private:
    void refreshLocalBranches();
    void refreshRemoteBranches();
    void applyLocalFilter();
    void applyRemoteFilter();

    Ui::BranchDialog *ui;
    QString m_repoPath;
    QVector<GitService::BranchInfo> m_localBranches;
    QMap<QString, QVector<GitService::BranchInfo>> m_remoteBranches; // remoteName → branches
};

#endif // BRANCH_DIALOG_H
