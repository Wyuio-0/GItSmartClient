#include "preferences_dialog.h"
#include "ui_preferences_dialog.h"

#include <QMessageBox>

PreferencesDialog::PreferencesDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::PreferencesDialog)
{
    ui->setupUi(this);
    ui->comboTheme->addItems({QStringLiteral("浅色"), QStringLiteral("深色"), QStringLiteral("跟随系统")});
    ui->comboLanguage->addItems({QStringLiteral("中文"), QStringLiteral("English")});
    ui->editDefaultRepoPath->setText(QStringLiteral("D:/project"));

    connect(ui->buttonSave, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this,
                                 QStringLiteral("偏好设置"),
                                 QStringLiteral("原型设置已应用，未写入配置文件。"));
        accept();
    });
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

PreferencesDialog::~PreferencesDialog()
{
    delete ui;
}
