#ifndef CLONE_DIALOG_H
#define CLONE_DIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui {
class CloneDialog;
}
QT_END_NAMESPACE

class CloneDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CloneDialog(QWidget *parent = nullptr);
    ~CloneDialog();

    QString localPath() const;
    QString repositoryUrl() const;
    QString errorMessage() const;

private slots:
    void onBrowseClicked();
    void onCloneClicked();

private:
    Ui::CloneDialog *ui;
    QString m_errorMessage;
};

#endif // CLONE_DIALOG_H
