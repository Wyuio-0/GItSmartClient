#ifndef AI_SETTINGS_DIALOG_H
#define AI_SETTINGS_DIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui {
class AiSettingsDialog;
}
QT_END_NAMESPACE

class AiSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AiSettingsDialog(QWidget *parent = nullptr);
    ~AiSettingsDialog();

private:
    Ui::AiSettingsDialog *ui;
};

#endif // AI_SETTINGS_DIALOG_H
