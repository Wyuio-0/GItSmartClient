#ifndef HELP_DIALOG_H
#define HELP_DIALOG_H

#include <QDialog>
#include <QMap>

class QTreeWidgetItem;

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

private slots:
    void onTreeItemClicked(QTreeWidgetItem *item, int column);

private:
    void buildHelpTree();
    void buildContentMap();
    QTreeWidgetItem *addSection(QTreeWidgetItem *parent,
                                 const QString &title,
                                 const QString &key,
                                 const QString &icon = QString());

    Ui::HelpDialog *ui;
    QMap<QString, QString> m_contentMap;  // key → HTML content
};

#endif // HELP_DIALOG_H
