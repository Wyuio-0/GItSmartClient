#include "merge_dialog.h"
#include "gitservice.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

MergeDialog::MergeDialog(const QString &repoPath, QWidget *parent)
    : QDialog(parent)
    , m_repoPath(repoPath)
    , m_branchList(nullptr)
    , m_buttonBox(nullptr)
{
    setWindowTitle(QStringLiteral("合并分支"));
    resize(420, 360);

    auto *layout = new QVBoxLayout(this);

    auto *label = new QLabel(QStringLiteral("选择要合并到当前分支的分支："), this);
    layout->addWidget(label);

    m_branchList = new QListWidget(this);
    layout->addWidget(m_branchList);

    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttonBox->button(QDialogButtonBox::Ok)->setText(QStringLiteral("合并"));
    m_buttonBox->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    layout->addWidget(m_buttonBox);

    connect(m_buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        if (m_branchList->currentItem() == nullptr) {
            QMessageBox::information(this,
                                     QStringLiteral("未选择分支"),
                                     QStringLiteral("请先选择一个分支。"));
            return;
        }
        accept();
    });
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    refreshBranchList();
}

QString MergeDialog::selectedBranch() const
{
    if (m_branchList->currentItem() == nullptr) {
        return QString();
    }
    return m_branchList->currentItem()->text();
}

void MergeDialog::refreshBranchList()
{
    m_branchList->clear();

    QVector<GitService::BranchInfo> branches;
    QString errorHint;
    const GitService::Result result = GitService::listBranches(m_repoPath, &branches, &errorHint);

    if (!result.success) {
        m_branchList->addItem(QStringLiteral("（无法获取分支列表：%1）").arg(errorHint));
        return;
    }

    for (const auto &b : branches) {
        QString label = b.name;
        if (b.isCurrent) {
            label += QStringLiteral("  [当前]");
        } else if (b.isRemote) {
            label += QStringLiteral("  [远程]");
        }
        auto *item = new QListWidgetItem(label, m_branchList);
        if (b.isCurrent) {
            item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
            QFont f = item->font();
            f.setItalic(true);
            item->setFont(f);
        }
    }
}
