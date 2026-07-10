#ifndef MERGE_DIALOG_H
#define MERGE_DIALOG_H

#include <QDialog>

class QListWidget;
class QDialogButtonBox;

class MergeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MergeDialog(const QString &repoPath, QWidget *parent = nullptr);
    QString selectedBranch() const;

private:
    void refreshBranchList();

    QString m_repoPath;
    QListWidget *m_branchList;
    QDialogButtonBox *m_buttonBox;
};

#endif // MERGE_DIALOG_H
