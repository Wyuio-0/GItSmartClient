#include "merge_dialog.h"
#include "ui_merge_dialog.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QTableWidgetItem>

namespace {
constexpr int TypeRole = Qt::UserRole + 1;   // "local" or "remote"
}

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

    ui->tableBranches->setColumnCount(2);
    ui->tableBranches->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("分支名"), QStringLiteral("类型")});
    ui->tableBranches->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->tableBranches->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    connect(ui->editBranchSearch, &QLineEdit::textChanged,
            this, &MergeDialog::onSearchTextChanged);
    connect(ui->buttonMerge, &QPushButton::clicked,
            this, &MergeDialog::onMergeClicked);
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->tableBranches, &QTableWidget::itemDoubleClicked,
            this, &MergeDialog::onTableDoubleClicked);

    refreshBranches();
}

MergeDialog::~MergeDialog()
{
    delete ui;
}

QString MergeDialog::selectedBranch() const
{
    const int currentRow = ui->tableBranches->currentRow();
    if (currentRow < 0) {
        return QString();
    }
    QTableWidgetItem *nameItem = ui->tableBranches->item(currentRow, 0);
    if (nameItem == nullptr || nameItem->text().isEmpty()) {
        return QString();
    }
    QString text = nameItem->text();
    // 去掉本地分支的 ● 标记
    text.remove(QStringLiteral("● "));
    // 去掉追踪分支的 [remote] 标记
    text.remove(QStringLiteral("[remote] "));
    return text.trimmed();
}

void MergeDialog::onSearchTextChanged()
{
    applyFilter();
}

void MergeDialog::refreshBranches()
{
    ui->tableBranches->setRowCount(0);

    QVector<GitService::BranchInfo> branches;
    QString errorHint;
    const GitService::Result result = GitService::listBranches(m_repoPath,
                                                                &branches,
                                                                &errorHint);
    if (!result.success) {
        ui->tableBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(
            QStringLiteral("（获取分支列表失败）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableBranches->setItem(0, 0, hintItem);
        return;
    }

    int row = 0;

    // ── 本地分支 ──
    for (const GitService::BranchInfo &info : branches) {
        if (info.isRemote) {
            continue;
        }
        ui->tableBranches->insertRow(row);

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
        nameItem->setData(TypeRole, QStringLiteral("local"));
        ui->tableBranches->setItem(row, 0, nameItem);

        auto *typeItem = new QTableWidgetItem(QStringLiteral("本地"));
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setForeground(QColor(0x99, 0x99, 0x99));
        ui->tableBranches->setItem(row, 1, typeItem);

        ++row;
    }

    // ── 追踪分支（origin/xxx） ──
    for (const GitService::BranchInfo &info : branches) {
        if (!info.isRemote) {
            continue;
        }
        ui->tableBranches->insertRow(row);

        QString displayName = QStringLiteral("[remote] ") + info.name;
        auto *nameItem = new QTableWidgetItem(displayName);
        nameItem->setData(TypeRole, QStringLiteral("remote"));
        ui->tableBranches->setItem(row, 0, nameItem);

        auto *typeItem = new QTableWidgetItem(QStringLiteral("追踪（需先 Fetch）"));
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setForeground(QColor(0x99, 0x99, 0x99));
        ui->tableBranches->setItem(row, 1, typeItem);

        ++row;
    }

    if (ui->tableBranches->rowCount() == 0) {
        ui->tableBranches->setRowCount(1);
        auto *hintItem = new QTableWidgetItem(QStringLiteral("（当前没有任何分支）"));
        hintItem->setFlags(hintItem->flags() & ~Qt::ItemIsSelectable);
        hintItem->setForeground(Qt::gray);
        ui->tableBranches->setItem(0, 0, hintItem);
    }
}

void MergeDialog::applyFilter()
{
    const QString keyword = ui->editBranchSearch->text().trimmed();
    for (int row = 0; row < ui->tableBranches->rowCount(); ++row) {
        QTableWidgetItem *nameItem = ui->tableBranches->item(row, 0);
        if (nameItem == nullptr) {
            continue;
        }
        const bool visible = keyword.isEmpty()
                             || nameItem->text().contains(keyword, Qt::CaseInsensitive);
        ui->tableBranches->setRowHidden(row, !visible);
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
        QStringLiteral("确定要将「%1」合并到当前分支吗？").arg(branch),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    accept();
}

void MergeDialog::onTableDoubleClicked(QTableWidgetItem * /*item*/)
{
    onMergeClicked();
}
