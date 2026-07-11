#ifndef MERGE_DIALOG_H
#define MERGE_DIALOG_H

#include <QDialog>

#include "gitservice.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MergeDialog;
}
QT_END_NAMESPACE

class QTableWidgetItem;

class MergeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MergeDialog(const QString &repoPath, QWidget *parent = nullptr);
    ~MergeDialog();

    QString selectedBranch() const;

private slots:
    void onSearchTextChanged();
    void onMergeClicked();
    void onLocalTableDoubleClicked(QTableWidgetItem *item);

private:
    void refreshLocalBranches();
    void applyLocalFilter();

    Ui::MergeDialog *ui;
    QString m_repoPath;
};

#endif // MERGE_DIALOG_H
