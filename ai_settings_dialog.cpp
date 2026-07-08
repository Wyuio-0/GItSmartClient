#include "ai_settings_dialog.h"
#include "ui_ai_settings_dialog.h"

#include <QMessageBox>

AiSettingsDialog::AiSettingsDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::AiSettingsDialog)
{
    ui->setupUi(this);
    ui->editApiUrl->setText(QStringLiteral("https://api.example.com/v1/chat/completions"));
    ui->editApiKey->setText(QStringLiteral("sk-prototype-demo"));
    ui->editModelName->setText(QStringLiteral("gpt-4.1"));
    ui->spinTimeout->setValue(30);

    connect(ui->buttonTestConnection, &QPushButton::clicked, this, [this]() {
        const bool success = !ui->editApiUrl->text().trimmed().isEmpty()
                             && !ui->editModelName->text().trimmed().isEmpty();
        if (success) {
            QMessageBox::information(this,
                                     QStringLiteral("测试连接"),
                                     QStringLiteral("连接成功（原型模拟）"));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("测试连接"),
                                 QStringLiteral("连接失败：请先填写 API 地址和模型名称。"));
        }
    });

    connect(ui->buttonSave, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this,
                                 QStringLiteral("保存成功"),
                                 QStringLiteral("AI 配置已保存到原型状态，未写入磁盘。"));
        accept();
    });
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

AiSettingsDialog::~AiSettingsDialog()
{
    delete ui;
}
