#ifndef REMOTE_DIALOG_H
#define REMOTE_DIALOG_H

#include <QDialog>

#include "gitservice.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class RemoteDialog;
}
QT_END_NAMESPACE

class RemoteDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RemoteDialog(const QString &repoPath, QWidget *parent = nullptr);
    ~RemoteDialog();

private slots:
    void onAddRemoteClicked();
    void onRemoveRemoteClicked();

private:
    void refreshRemoteList();
    void showAddRemoteDialog();
    void showRemoveRemoteDialog();

    Ui::RemoteDialog *ui;
    QString m_repoPath;
};

#endif // REMOTE_DIALOG_H
