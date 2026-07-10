#ifndef MERGE_DIALOG_H
#define MERGE_DIALOG_H

#include <QDialog>
#include <QMap>

#include "gitservice.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MergeDialog;
}
QT_END_NAMESPACE

class QTableWidgetItem;
class QListWidget;
class QTreeWidgetItem;
class QDialogButtonBox;

class MergeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MergeDialog(const QString &repoPath, QWidget *parent = nullptr);
    ~MergeDialog();

    QString selectedBranch() const;

private slots:
    void onComboViewChanged(int index);
    void onSearchTextChanged();
    void onMergeClicked();
    void onLocalTableDoubleClicked(QTableWidgetItem *item);
    void onRemoteTreeDoubleClicked(QTreeWidgetItem *item);

private:
    QListWidget *m_branchList;
    QDialogButtonBox *m_buttonBox;
    void refreshLocalBranches();
    void refreshBranchList();
    void refreshRemoteBranches();
    void applyLocalFilter();
    void applyRemoteFilter();

    Ui::MergeDialog *ui;
    QString m_repoPath;
    QVector<GitService::BranchInfo> m_localBranches;
    QMap<QString, QVector<GitService::BranchInfo>> m_remoteBranches;
};

#endif // MERGE_DIALOG_H
