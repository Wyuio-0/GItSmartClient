#ifndef REMOTE_DIALOG_H
#define REMOTE_DIALOG_H

#include <QDialog>

class QListWidget;
class QPushButton;

class RemoteDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RemoteDialog(const QString &repoPath, QWidget *parent = nullptr);

private slots:
    void onAddRemote();
    void onRemoveRemote();
    void refreshRemoteList();

private:
    QString m_repoPath;
    QListWidget *m_remoteList;
    QPushButton *m_addButton;
    QPushButton *m_removeButton;
};

#endif // REMOTE_DIALOG_H
