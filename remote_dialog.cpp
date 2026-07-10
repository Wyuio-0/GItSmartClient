#include "remote_dialog.h"
#include "ui_remote_dialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidgetItem>
#include <QVBoxLayout>

RemoteDialog::RemoteDialog(const QString &repoPath, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::RemoteDialog)
    , m_repoPath(repoPath)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    // 去掉按钮默认的蓝色聚焦边框，保持普通悬停效果
    setStyleSheet(QStringLiteral(
        "QPushButton { outline: none; }"
        "QPushButton:focus { outline: none; }"));

    ui->tableRemotes->setColumnCount(2);
    ui->tableRemotes->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("远端名称"), QStringLiteral("URL")});
    ui->tableRemotes->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ui->tableRemotes->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    connect(ui->buttonAddRemote, &QPushButton::clicked,
            this, &RemoteDialog::onAddRemoteClicked);
    connect(ui->buttonRemoveRemote, &QPushButton::clicked,
            this, &RemoteDialog::onRemoveRemoteClicked);
    connect(ui->buttonClose, &QPushButton::clicked,
            this, &QDialog::close);

    refreshRemoteList();
}

RemoteDialog::~RemoteDialog()
{
    delete ui;
}

void RemoteDialog::refreshRemoteList()
{
    ui->tableRemotes->setRowCount(0);

    QVector<GitService::RemoteInfo> remotes;
    QString errorHint;
    const GitService::Result result = GitService::listRemotes(m_repoPath, &remotes, &errorHint);

    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("获取远端列表失败"),
                             errorHint.isEmpty()
                                 ? result.toString()
                                 : errorHint);
        return;
    }

    if (remotes.isEmpty()) {
        ui->tableRemotes->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(QStringLiteral("（当前没有远端仓库）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableRemotes->setItem(0, 0, hintItem);
        ui->tableRemotes->setSpan(0, 0, 1, 2);
        return;
    }

    for (const GitService::RemoteInfo &info : remotes) {
        const int row = ui->tableRemotes->rowCount();
        ui->tableRemotes->insertRow(row);
        ui->tableRemotes->setItem(row, 0, new QTableWidgetItem(info.name));
        ui->tableRemotes->setItem(row, 1, new QTableWidgetItem(info.fetchUrl));
    }
}

void RemoteDialog::onAddRemoteClicked()
{
    showAddRemoteDialog();
}

void RemoteDialog::onRemoveRemoteClicked()
{
    showRemoveRemoteDialog();
}

void RemoteDialog::showAddRemoteDialog()
{
    // 弹出添加远端对话框
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("添加远端仓库"));
    dlg.setFixedSize(420, 200);

    auto *layout = new QVBoxLayout(&dlg);
    auto *nameLayout = new QHBoxLayout();
    auto *nameLabel = new QLabel(QStringLiteral("远端名称："), &dlg);
    auto *nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText(QStringLiteral("例如：origin"));
    nameLayout->addWidget(nameLabel);
    nameLayout->addWidget(nameEdit);

    auto *urlLayout = new QHBoxLayout();
    auto *urlLabel = new QLabel(QStringLiteral("远端 URL："), &dlg);
    auto *urlEdit = new QLineEdit(&dlg);
    urlEdit->setPlaceholderText(QStringLiteral("例如：https://github.com/user/repo.git"));
    urlLayout->addWidget(urlLabel);
    urlLayout->addWidget(urlEdit);

    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    auto *okButton = new QPushButton(QStringLiteral("添加"), &dlg);
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), &dlg);
    buttonLayout->addWidget(okButton);
    buttonLayout->addWidget(cancelButton);

    layout->addLayout(nameLayout);
    layout->addLayout(urlLayout);
    layout->addStretch();
    layout->addLayout(buttonLayout);

    connect(okButton, &QPushButton::clicked, &dlg, [&dlg, nameEdit, urlEdit]() {
        dlg.done(QDialog::Accepted);
    });
    connect(cancelButton, &QPushButton::clicked, &dlg, [&dlg]() {
        dlg.reject();
    });

    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    const QString name = nameEdit->text().trimmed();
    const QString url = urlEdit->text().trimmed();

    if (name.isEmpty() || url.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("输入不完整"),
                             QStringLiteral("远端名称和 URL 不能为空。"));
        return;
    }

    const GitService::Result result = GitService::addRemote(m_repoPath, name, url);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("添加远端失败"),
                             QStringLiteral("git remote add 执行失败：\n%1")
                                 .arg(result.standardError));
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("添加成功"),
                             QStringLiteral("已添加远端仓库「%1」。").arg(name));
    refreshRemoteList();
}

void RemoteDialog::showRemoveRemoteDialog()
{
    // 检查是否选中了某行
    const int currentRow = ui->tableRemotes->currentRow();
    if (currentRow < 0) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择远端"),
                                 QStringLiteral("请先在列表中选中要删除的远端仓库。"));
        return;
    }

    QTableWidgetItem *nameItem = ui->tableRemotes->item(currentRow, 0);
    if (nameItem == nullptr || nameItem->text().isEmpty()
        || nameItem->text().startsWith(QStringLiteral("（"))) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择远端"),
                                 QStringLiteral("请先在列表中选中要删除的远端仓库。"));
        return;
    }

    const QString remoteName = nameItem->text();

    const QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除远端仓库「%1」吗？\n此操作不可撤销。").arg(remoteName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (reply != QMessageBox::Yes) {
        return;
    }

    const GitService::Result result = GitService::removeRemote(m_repoPath, remoteName);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("删除远端失败"),
                             QStringLiteral("git remote remove 执行失败：\n%1")
                                 .arg(result.standardError));
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("删除成功"),
                             QStringLiteral("已删除远端仓库「%1」。").arg(remoteName));
    refreshRemoteList();
}
