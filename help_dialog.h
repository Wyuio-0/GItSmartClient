#ifndef HELP_DIALOG_H
#define HELP_DIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui {
class HelpDialog;
}
QT_END_NAMESPACE

class HelpDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HelpDialog(QWidget *parent = nullptr);
    ~HelpDialog();

private:
    Ui::HelpDialog *ui;
};

#endif // HELP_DIALOG_H
