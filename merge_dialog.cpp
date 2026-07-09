#include "merge_dialog.h"
#include "ui_merge_dialog.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QTableWidgetItem>
#include <QTreeWidgetItem>

MergeDialog::MergeDialog(const QString &repoPath, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::MergeDialog)
    , m_repoPath(repoPath)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    setStyleSheet(QStringLiteral(
        "QPushButton { outline: none; }"
        "QPushButton:focus { outline: none; }"));

    ui->tableLocalBranches->setColumnCount(1);
    ui->tableLocalBranches->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("分支名")});
    ui->tableLocalBranches->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);

    connect(ui->comboView, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MergeDialog::onComboViewChanged);
    connect(ui->editBranchSearch, &QLineEdit::textChanged,
            this, &MergeDialog::onSearchTextChanged);
    connect(ui->buttonMerge, &QPushButton::clicked,
            this, &MergeDialog::onMergeClicked);
    connect(ui->buttonMergeRemote, &QPushButton::clicked,
            this, &MergeDialog::onMergeClicked);
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->buttonCancelRemote, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->tableLocalBranches, &QTableWidget::itemDoubleClicked,
            this, &MergeDialog::onLocalTableDoubleClicked);
    connect(ui->treeRemoteBranches, &QTreeWidget::itemDoubleClicked,
            this, &MergeDialog::onRemoteTreeDoubleClicked);

    refreshLocalBranches();
    refreshRemoteBranches();
}

MergeDialog::~MergeDialog()
{
    delete ui;
}

QString MergeDialog::selectedBranch() const
{
    if (ui->comboView->currentIndex() == 0) {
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
    } else {
        QTreeWidgetItem *currentItem = ui->treeRemoteBranches->currentItem();
        if (currentItem == nullptr) {
            return QString();
        }
        if (currentItem->parent() == nullptr) {
            return QString();
        }
        const QString remoteName = currentItem->parent()->text(0);
        const QString branchName = currentItem->text(0);
        return remoteName + QStringLiteral("/") + branchName;
    }
}

void MergeDialog::onComboViewChanged(int index)
{
    ui->stackedWidget->setCurrentIndex(index);
    if (index == 0) {
        refreshLocalBranches();
    } else {
        refreshRemoteBranches();
    }
}

void MergeDialog::onSearchTextChanged()
{
    if (ui->comboView->currentIndex() == 0) {
        applyLocalFilter();
    } else {
        applyRemoteFilter();
    }
}

void MergeDialog::refreshLocalBranches()
{
    m_localBranches.clear();
    ui->tableLocalBranches->setRowCount(0);

    QString errorHint;
    const GitService::Result result = GitService::listBranches(m_repoPath,
                                                                &m_localBranches,
                                                                &errorHint);
    if (!result.success) {
        ui->tableLocalBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(
            QStringLiteral("（获取分支列表失败）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableLocalBranches->setItem(0, 0, hintItem);
        return;
    }

    int row = 0;
    for (const GitService::BranchInfo &info : m_localBranches) {
        if (info.isRemote) {
            continue;
        }
        ui->tableLocalBranches->insertRow(row);

        QString displayName = info.name;
        if (info.isCurrent) {
            displayName = QStringLiteral("● ") + info.name;
        }

        auto *nameItem = new QTableWidgetItem(displayName);
        if (info.isCurrent) {
            QFont boldFont = nameItem->font();
            boldFont.setBold(true);
            nameItem->setFont(boldFont);
        }
        ui->tableLocalBranches->setItem(row, 0, nameItem);
        ++row;
    }

    if (ui->tableLocalBranches->rowCount() == 0) {
        ui->tableLocalBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(QStringLiteral("（当前没有本地分支）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableLocalBranches->setItem(0, 0, hintItem);
    }
}

void MergeDialog::applyLocalFilter()
{
    const QString keyword = ui->editBranchSearch->text().trimmed();
    for (int row = 0; row < ui->tableLocalBranches->rowCount(); ++row) {
        QTableWidgetItem *nameItem = ui->tableLocalBranches->item(row, 0);
        if (nameItem == nullptr) {
            continue;
        }
        const bool visible = keyword.isEmpty()
                             || nameItem->text().contains(keyword, Qt::CaseInsensitive);
        ui->tableLocalBranches->setRowHidden(row, !visible);
    }
}

void MergeDialog::refreshRemoteBranches()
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

void MergeDialog::applyRemoteFilter()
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

void MergeDialog::onMergeClicked()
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
        QStringLiteral("确认合并"),
        QStringLiteral("确定要将分支「%1」合并到当前分支吗？").arg(branch),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    accept();
}

void MergeDialog::onLocalTableDoubleClicked(QTableWidgetItem * /*item*/)
{
    onMergeClicked();
}

void MergeDialog::onRemoteTreeDoubleClicked(QTreeWidgetItem *item)
{
    if (item == nullptr || item->parent() == nullptr) {
        return;
    }
    onMergeClicked();
}
