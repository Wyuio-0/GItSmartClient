#ifndef BRANCH_DIALOG_H
#define BRANCH_DIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui {
class BranchDialog;
}
QT_END_NAMESPACE

class BranchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BranchDialog(const QString &currentBranch, QWidget *parent = nullptr);
    ~BranchDialog();

    QString selectedBranch() const;

private:
    void applyFilter();

    Ui::BranchDialog *ui;
};

#endif // BRANCH_DIALOG_H
