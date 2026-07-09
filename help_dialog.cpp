#include "help_dialog.h"
#include "ui_help_dialog.h"

HelpDialog::HelpDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::HelpDialog)
{
    ui->setupUi(this);
    ui->textHelp->setPlainText(QStringLiteral(
        "Git 智能客户端原型使用说明\n\n"
        "1. 启动后先打开本地仓库，或者通过克隆仓库进入工作区。\n"
        "2. 左侧列表支持搜索和“只看变更文件”过滤。\n"
        "3. 左键已修改文件可切换待提交状态，右键任意文件可打开内容预览。\n"
        "4. 底部提交区支持原型级 AI 生成和提交模拟。\n"
        "5. 所有 Git、AI、配置读写能力当前都未接入真实后端。"));

    connect(ui->buttonClose, &QPushButton::clicked, this, &QDialog::accept);
}

HelpDialog::~HelpDialog()
{
    delete ui;
}
