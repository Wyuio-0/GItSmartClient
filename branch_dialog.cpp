#include "branch_dialog.h"
#include "ui_branch_dialog.h"
#include "remote_branch_dialog.h"

#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QTableWidgetItem>
#include <QTreeWidgetItem>

BranchDialog::BranchDialog(const QString &repoPath, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::BranchDialog)
    , m_repoPath(repoPath)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    setStyleSheet(QStringLiteral(
        "QPushButton { outline: none; }"
        "QPushButton:focus { outline: none; }"));

    // 本地分支表格列
    ui->tableLocalBranches->setColumnCount(2);
    ui->tableLocalBranches->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("分支名"), QStringLiteral("上游跟踪")});
    ui->tableLocalBranches->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->tableLocalBranches->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    // ComboBox 切换视图
    connect(ui->comboView, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BranchDialog::onComboViewChanged);

    // 搜索
    connect(ui->editBranchSearch, &QLineEdit::textChanged,
            this, &BranchDialog::onSearchTextChanged);

    // 本地分支按钮
    connect(ui->buttonAddBranch, &QPushButton::clicked,
            this, &BranchDialog::onAddBranchClicked);
    connect(ui->buttonDeleteBranch, &QPushButton::clicked,
            this, &BranchDialog::onDeleteBranchClicked);
    connect(ui->buttonSwitchBranch, &QPushButton::clicked,
            this, &BranchDialog::onSwitchBranchClicked);
    connect(ui->buttonSetUpstream, &QPushButton::clicked,
            this, &BranchDialog::onSetUpstreamClicked);
    connect(ui->buttonCheckoutRemote, &QPushButton::clicked,
            this, &BranchDialog::onCheckoutRemoteBranchClicked);
    connect(ui->tableLocalBranches, &QTableWidget::itemDoubleClicked,
            this, &BranchDialog::onLocalTableDoubleClicked);

    // 关闭按钮
    connect(ui->buttonCloseLocal, &QPushButton::clicked, this, &QDialog::close);
    connect(ui->buttonCloseRemote, &QPushButton::clicked, this, &QDialog::close);

    refreshLocalBranches();
    refreshRemoteBranches();
}

BranchDialog::~BranchDialog()
{
    delete ui;
}

QString BranchDialog::selectedBranch() const
{
    if (ui->comboView->currentIndex() != 0) {
        return QString();
    }
    const int currentRow = ui->tableLocalBranches->currentRow();
    if (currentRow < 0) {
        return QString();
    }
    QTableWidgetItem *nameItem = ui->tableLocalBranches->item(currentRow, 0);
    if (nameItem == nullptr || nameItem->text().isEmpty()) {
        return QString();
    }
    QString text = nameItem->text();
    text.remove(QStringLiteral("● "));
    return text.trimmed();
}

// ========== 视图切换 ==========

void BranchDialog::onComboViewChanged(int index)
{
    ui->stackedWidget->setCurrentIndex(index);
    if (index == 0) {
        refreshLocalBranches();
    } else {
        refreshRemoteBranches();
    }
}

// ========== 搜索 ==========

void BranchDialog::onSearchTextChanged()
{
    if (ui->comboView->currentIndex() == 0) {
        applyLocalFilter();
    } else {
        applyRemoteFilter();
    }
}

// ========== 本地分支 ==========

void BranchDialog::refreshLocalBranches()
{
    m_localBranches.clear();
    ui->tableLocalBranches->setRowCount(0);

    // 用 git branch -vv 获取上游信息
    const GitService::Result result = GitService::runGitCommand(
        m_repoPath,
        QStringList{QStringLiteral("branch"),
                    QStringLiteral("-vv")});
    if (!result.success) {
        ui->tableLocalBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(
            QStringLiteral("（获取分支列表失败）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableLocalBranches->setItem(0, 0, hintItem);
        ui->tableLocalBranches->setSpan(0, 0, 1, 2);
        return;
    }

    const QStringList lines = result.standardOutput.split(
        QStringLiteral("\n"), Qt::SkipEmptyParts);

    for (const QString &line : lines) {
        QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }

        bool isCurrent = false;
        QString name;
        QString upstream;

        // 解析 * 标记
        if (trimmed.startsWith(QLatin1Char('*'))) {
            isCurrent = true;
            trimmed = trimmed.mid(1).trimmed();
        }

        // 解析分支名（第一个空格前）
        const int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
        if (spaceIdx < 0) {
            name = trimmed;
        } else {
            name = trimmed.left(spaceIdx);
            QString rest = trimmed.mid(spaceIdx + 1).trimmed();

            // 解析 [upstream] 信息
            const int bracketStart = rest.indexOf(QLatin1Char('['));
            const int bracketEnd = rest.indexOf(QLatin1Char(']'));
            if (bracketStart >= 0 && bracketEnd > bracketStart) {
                upstream = rest.mid(bracketStart + 1, bracketEnd - bracketStart - 1);
                // 去掉可能的后缀如 : ahead 1
                const int colonIdx = upstream.indexOf(QLatin1Char(':'));
                if (colonIdx >= 0) {
                    upstream = upstream.left(colonIdx).trimmed();
                }
            }
        }

        if (name.isEmpty()) {
            continue;
        }

        GitService::BranchInfo info;
        info.name = name;
        info.isCurrent = isCurrent;
        info.isRemote = false;
        m_localBranches.append(info);
        // 把 upstream 暂存在一个 map 里（用 branch name 索引）
        // 实际上我们直接在表格里设置即可
    }

    // 重新解析一次，填充表格
    // 第二次解析，直接构建表格
    ui->tableLocalBranches->setRowCount(0);

    const QStringList lines2 = result.standardOutput.split(
        QStringLiteral("\n"), Qt::SkipEmptyParts);

    for (const QString &line : lines2) {
        QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }

        bool isCurrent = false;
        QString name;
        QString upstream;

        if (trimmed.startsWith(QLatin1Char('*'))) {
            isCurrent = true;
            trimmed = trimmed.mid(1).trimmed();
        }

        const int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
        if (spaceIdx < 0) {
            name = trimmed;
        } else {
            name = trimmed.left(spaceIdx);
            QString rest = trimmed.mid(spaceIdx + 1).trimmed();
            const int bracketStart = rest.indexOf(QLatin1Char('['));
            const int bracketEnd = rest.indexOf(QLatin1Char(']'));
            if (bracketStart >= 0 && bracketEnd > bracketStart) {
                upstream = rest.mid(bracketStart + 1, bracketEnd - bracketStart - 1);
                const int colonIdx = upstream.indexOf(QLatin1Char(':'));
                if (colonIdx >= 0) {
                    upstream = upstream.left(colonIdx).trimmed();
                }
            }
        }

        if (name.isEmpty()) {
            continue;
        }

        const int row = ui->tableLocalBranches->rowCount();
        ui->tableLocalBranches->insertRow(row);

        QString displayName = name;
        if (isCurrent) {
            displayName = QStringLiteral("● ") + name;
        }

        auto *nameItem = new QTableWidgetItem(displayName);
        if (isCurrent) {
            QFont boldFont = nameItem->font();
            boldFont.setBold(true);
            nameItem->setFont(boldFont);
        }
        ui->tableLocalBranches->setItem(row, 0, nameItem);

        auto *upstreamItem = new QTableWidgetItem(
            upstream.isEmpty() ? QStringLiteral("—") : upstream);
        if (isCurrent) {
            QFont boldFont = upstreamItem->font();
            boldFont.setBold(true);
            upstreamItem->setFont(boldFont);
        }
        ui->tableLocalBranches->setItem(row, 1, upstreamItem);
    }

    if (ui->tableLocalBranches->rowCount() == 0) {
        ui->tableLocalBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(QStringLiteral("（当前没有本地分支）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableLocalBranches->setItem(0, 0, hintItem);
        ui->tableLocalBranches->setSpan(0, 0, 1, 2);
    }
}

void BranchDialog::applyLocalFilter()
{
    const QString keyword = ui->editBranchSearch->text().trimmed();
    for (int row = 0; row < ui->tableLocalBranches->rowCount(); ++row) {
        QTableWidgetItem *nameItem = ui->tableLocalBranches->item(row, 0);
        if (nameItem == nullptr) {
            continue;
        }
        if (ui->tableLocalBranches->columnSpan(row, 0) > 1) {
            continue;
        }
        const bool visible = keyword.isEmpty()
                             || nameItem->text().contains(keyword, Qt::CaseInsensitive);
        ui->tableLocalBranches->setRowHidden(row, !visible);
    }
}

void BranchDialog::onAddBranchClicked()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        QStringLiteral("添加分支"),
        QStringLiteral("请输入新分支名称："),
        QLineEdit::Normal,
        QString(),
        &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }

    const GitService::Result result = GitService::createBranch(m_repoPath, name.trimmed());
    if (!result.success) {
        // 检查是否因为仓库无提交记录导致失败
        const GitService::Result headCheck = GitService::runGitCommand(
            m_repoPath,
            QStringList{QStringLiteral("rev-parse"), QStringLiteral("HEAD")},
            3000);
        if (!headCheck.success || headCheck.standardOutput.trimmed().isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("无法创建分支"),
                                 QStringLiteral("当前仓库还没有任何提交记录，无法创建分支。\n\n"
                                                "请先进行首次提交（commit），"
                                                "或通过「远程分支」标签页 checkout 远端分支：\n"
                                                "git checkout -b %1 origin/%1")
                                     .arg(name.trimmed()));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("添加分支失败"),
                                 QStringLiteral("git branch 执行失败：\n%1")
                                     .arg(result.standardError));
        }
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("添加成功"),
                             QStringLiteral("已创建分支「%1」。").arg(name.trimmed()));
    refreshLocalBranches();
}

void BranchDialog::onDeleteBranchClicked()
{
    const QString branch = selectedBranch();
    if (branch.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择分支"),
                                 QStringLiteral("请先在列表中选中一个分支。"));
        return;
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除本地分支「%1」吗？\n此操作不可撤销。").arg(branch),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    const GitService::Result result = GitService::deleteBranch(m_repoPath, branch);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("删除分支失败"),
                             QStringLiteral("git branch -d 执行失败：\n%1")
                                 .arg(result.standardError));
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("删除成功"),
                             QStringLiteral("已删除分支「%1」。").arg(branch));
    refreshLocalBranches();
}

void BranchDialog::onSwitchBranchClicked()
{
    const QString branch = selectedBranch();
    if (branch.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择分支"),
                                 QStringLiteral("请先在列表中选中一个分支。"));
        return;
    }

    const GitService::Result result = GitService::switchBranch(m_repoPath, branch);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("切换分支失败"),
                             QStringLiteral("git checkout 执行失败：\n%1")
                                 .arg(result.standardError));
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("切换成功"),
                             QStringLiteral("已切换到分支「%1」。").arg(branch));
    accept();
}

void BranchDialog::onSetUpstreamClicked()
{
    const QString branch = selectedBranch();
    if (branch.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择分支"),
                                 QStringLiteral("请先在列表中选中一个分支。"));
        return;
    }

    // 获取远端列表
    QVector<GitService::RemoteInfo> remotes;
    QString errorHint;
    GitService::Result listResult = GitService::listRemotes(m_repoPath, &remotes, &errorHint);
    if (!listResult.success || remotes.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("没有远端仓库"),
                             QStringLiteral("当前仓库没有配置远端，无法设置上游。\n"
                                            "请先通过 Remote 按钮添加远端仓库。"));
        return;
    }

    // 用 RemoteBranchDialog 让用户选择具体的远程分支
    RemoteBranchDialog dlg(m_repoPath,
                           QStringLiteral("选择上游分支"),
                           this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const QString remoteBranch = dlg.selectedRemoteBranch();  // "origin/main"
    if (remoteBranch.isEmpty()) {
        return;
    }

    const GitService::Result result = GitService::setUpstreamBranch(
        m_repoPath, remoteBranch, branch);
    if (!result.success) {
        const QString errorMsg = result.standardError;
        if (errorMsg.contains(QStringLiteral("does not exist"), Qt::CaseInsensitive)) {
            QMessageBox::warning(this,
                                 QStringLiteral("无法设置上游"),
                                 QStringLiteral("远程分支「%1」不存在。\n\n"
                                                "请先通过 Fetch 确认远程分支列表，\n"
                                                "或使用 Push 将本地分支推送到远程（Push 会自动建立跟踪）。")
                                     .arg(remoteBranch));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("设置上游失败"),
                                 QStringLiteral("git branch --set-upstream-to 执行失败：\n%1")
                                     .arg(errorMsg));
        }
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("设置成功"),
                             QStringLiteral("已将分支的上游设置为「%1」。")
                                 .arg(remoteBranch));
    refreshLocalBranches();
}

void BranchDialog::onCheckoutRemoteBranchClicked()
{
    QTreeWidgetItem *currentItem = ui->treeRemoteBranches->currentItem();
    if (currentItem == nullptr || currentItem->parent() == nullptr) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择分支"),
                                 QStringLiteral("请在远程分支树中选择一个具体的分支（不要选远端名称）。"));
        return;
    }

    const QString remoteName = currentItem->parent()->text(0);
    const QString remoteBranch = currentItem->text(0);

    bool ok = false;
    const QString localName = QInputDialog::getText(
        this,
        QStringLiteral("检出远程分支"),
        QStringLiteral("请输入本地分支名称："),
        QLineEdit::Normal,
        remoteBranch,   // 默认与远程分支同名
        &ok);
    if (!ok || localName.trimmed().isEmpty()) {
        return;
    }

    // git checkout -b <localName> <remoteName/remoteBranch>
    const GitService::Result result = GitService::runGitCommand(
        m_repoPath,
        QStringList{QStringLiteral("checkout"),
                    QStringLiteral("-b"),
                    localName.trimmed(),
                    remoteName + QStringLiteral("/") + remoteBranch},
        15000);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("检出失败"),
                             QStringLiteral("git checkout 执行失败：\n%1")
                                 .arg(result.standardError));
        return;
    }

    QMessageBox::information(this,
                             QStringLiteral("检出成功"),
                             QStringLiteral("已将远程分支「%1/%2」检出到本地分支「%3」。")
                                 .arg(remoteName, remoteBranch, localName.trimmed()));
    refreshLocalBranches();
    accept();  // 关闭对话框，让主窗口刷新
}

void BranchDialog::onLocalTableDoubleClicked(QTableWidgetItem * /*item*/)
{
    onSwitchBranchClicked();
}

// ========== 远程分支 ==========

void BranchDialog::refreshRemoteBranches()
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

    // 分组：remoteName → branches
    for (const GitService::BranchInfo &info : allBranches) {
        if (!info.isRemote) {
            continue;
        }
        // 解析 remoteName/branchName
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
        root->setText(0, QStringLiteral("（当前没有远程分支）"));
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

void BranchDialog::applyRemoteFilter()
{
    const QString keyword = ui->editBranchSearch->text().trimmed();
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
