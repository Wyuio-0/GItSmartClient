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

    // ── 读取用户填写的配置 ──
    QString apiUrl()   const;  // 返回 API 地址
    QString apiKey()   const;  // 返回 API Key
    QString modelName() const; // 返回模型名称
    int     timeout()  const;  // 返回超时秒数

private:
    Ui::AiSettingsDialog *ui;
};

#endif // AI_SETTINGS_DIALOG_H
