#include "clone_dialog.h"
#include "ui_clone_dialog.h"

#include <QMessageBox>

CloneDialog::CloneDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::CloneDialog)
{
    ui->setupUi(this);
    ui->editRemoteUrl->setText(QStringLiteral("https://example.com/team/repo.git"));
    ui->editLocalPath->setText(QStringLiteral("D:/project/demo"));
    ui->labelProgress->setText(QStringLiteral("等待开始克隆"));

    connect(ui->buttonClone, &QPushButton::clicked, this, [this]() {
        ui->labelProgress->setText(QStringLiteral("原型模式：已模拟克隆完成"));
        QMessageBox::information(this,
                                 QStringLiteral("克隆完成"),
                                 QStringLiteral("当前为原型模式，未执行真实 clone，但会继续进入仓库界面。"));
        accept();
    });

    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

CloneDialog::~CloneDialog()
{
    delete ui;
}

QString CloneDialog::localPath() const
{
    return ui->editLocalPath->text().trimmed();
}
