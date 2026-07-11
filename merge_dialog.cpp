#include "merge_dialog.h"
#include "ui_merge_dialog.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QTableWidgetItem>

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

    connect(ui->editBranchSearch, &QLineEdit::textChanged,
            this, &MergeDialog::onSearchTextChanged);
    connect(ui->buttonMerge, &QPushButton::clicked,
            this, &MergeDialog::onMergeClicked);
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->tableLocalBranches, &QTableWidget::itemDoubleClicked,
            this, &MergeDialog::onLocalTableDoubleClicked);

    refreshLocalBranches();
}

MergeDialog::~MergeDialog()
{
    delete ui;
}

QString MergeDialog::selectedBranch() const
{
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

void MergeDialog::onSearchTextChanged()
{
    applyLocalFilter();
}

void MergeDialog::refreshLocalBranches()
{
    ui->tableLocalBranches->setRowCount(0);

    QVector<GitService::BranchInfo> branches;
    QString errorHint;
    const GitService::Result result = GitService::listBranches(m_repoPath,
                                                                &branches,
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
    for (const GitService::BranchInfo &info : branches) {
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
