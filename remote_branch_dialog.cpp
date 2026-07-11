#include "remote_branch_dialog.h"
#include "ui_remote_branch_dialog.h"

#include <QMessageBox>
#include <QTreeWidgetItem>

RemoteBranchDialog::RemoteBranchDialog(const QString &repoPath,
                                         const QString &title,
                                         QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::RemoteBranchDialog)
    , m_repoPath(repoPath)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowTitle(title);

    connect(ui->editSearch, &QLineEdit::textChanged,
            this, &RemoteBranchDialog::onSearchTextChanged);
    connect(ui->treeRemoteBranches, &QTreeWidget::itemDoubleClicked,
            this, &RemoteBranchDialog::onTreeDoubleClicked);
    connect(ui->buttonOk, &QPushButton::clicked,
            this, &RemoteBranchDialog::onOkClicked);
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);

    refreshRemoteBranches();
}

RemoteBranchDialog::~RemoteBranchDialog()
{
    delete ui;
}

QString RemoteBranchDialog::selectedRemoteBranch() const
{
    QTreeWidgetItem *currentItem = ui->treeRemoteBranches->currentItem();
    if (currentItem == nullptr || currentItem->parent() == nullptr) {
        return QString();
    }
    const QString remoteName = currentItem->parent()->text(0);
    const QString branchName = currentItem->text(0);
    return remoteName + QStringLiteral("/") + branchName;
}

void RemoteBranchDialog::onSearchTextChanged()
{
    applyFilter();
}

void RemoteBranchDialog::onTreeDoubleClicked(QTreeWidgetItem *item)
{
    if (item == nullptr || item->parent() == nullptr) {
        return;  // 双击了远端名（顶层节点），忽略
    }
    accept();
}

void RemoteBranchDialog::onOkClicked()
{
    const QString selected = selectedRemoteBranch();
    if (selected.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择分支"),
                                 QStringLiteral("请先在列表中选择一个远程分支。"));
        return;
    }
    accept();
}

void RemoteBranchDialog::refreshRemoteBranches()
{
    m_remoteBranches.clear();
    ui->treeRemoteBranches->clear();

    QVector<GitService::BranchInfo> allBranches;
    QString errorHint;
    const GitService::Result result = GitService::listBranches(m_repoPath,
                                                                &allBranches,
                                                                &errorHint);
    if (!result.success) {
        auto *root = new QTreeWidgetItem(ui->treeRemoteBranches);
        root->setText(0, QStringLiteral("（获取远程分支失败）"));
        root->setForeground(0, Qt::gray);
        return;
    }

    // 按远端分组
    for (const GitService::BranchInfo &info : allBranches) {
        if (!info.isRemote) {
            continue;
        }
        const int slashIdx = info.name.indexOf(QLatin1Char('/'));
        if (slashIdx < 0) {
            continue;
        }
        const QString remoteName = info.name.left(slashIdx);
        const QString branchName = info.name.mid(slashIdx + 1);
        GitService::BranchInfo leaf = info;
        leaf.name = branchName;
        m_remoteBranches[remoteName].append(leaf);
    }

    if (m_remoteBranches.isEmpty()) {
        auto *root = new QTreeWidgetItem(ui->treeRemoteBranches);
        root->setText(0, QStringLiteral("（当前没有远程分支，请先 Fetch）"));
        root->setForeground(0, Qt::gray);
        return;
    }

    for (auto it = m_remoteBranches.constBegin(); it != m_remoteBranches.constEnd(); ++it) {
        const QString &remoteName = it.key();
        const QVector<GitService::BranchInfo> &branches = it.value();

        auto *remoteNode = new QTreeWidgetItem(ui->treeRemoteBranches);
        remoteNode->setText(0, remoteName);
        QFont boldFont = remoteNode->font(0);
        boldFont.setBold(true);
        remoteNode->setFont(0, boldFont);

        for (const GitService::BranchInfo &info : branches) {
            auto *branchNode = new QTreeWidgetItem(remoteNode);
            branchNode->setText(0, info.name);
        }
    }

    ui->treeRemoteBranches->expandAll();
}

void RemoteBranchDialog::applyFilter()
{
    const QString keyword = ui->editSearch->text().trimmed();
    for (int i = 0; i < ui->treeRemoteBranches->topLevelItemCount(); ++i) {
        QTreeWidgetItem *remoteNode = ui->treeRemoteBranches->topLevelItem(i);
        if (remoteNode == nullptr) {
            continue;
        }
        bool anyChildVisible = false;
        for (int j = 0; j < remoteNode->childCount(); ++j) {
            QTreeWidgetItem *child = remoteNode->child(j);
            const bool visible = keyword.isEmpty()
                                 || child->text(0).contains(keyword, Qt::CaseInsensitive);
            child->setHidden(!visible);
            if (visible) {
                anyChildVisible = true;
            }
        }
        remoteNode->setHidden(!anyChildVisible && !keyword.isEmpty());
    }
}
