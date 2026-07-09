#include "branch_dialog.h"
#include "ui_branch_dialog.h"

#include <QListWidgetItem>
#include <QMessageBox>

BranchDialog::BranchDialog(const QString &currentBranch, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::BranchDialog)
{
    ui->setupUi(this);

    const QString marker = QStringLiteral("● ");
    ui->listLocalBranches->addItems({
        marker + currentBranch,
        QStringLiteral("feature/prototype"),
        QStringLiteral("release/v2.0")
    });
    ui->listRemoteBranches->addItems({
        QStringLiteral("origin/main"),
        QStringLiteral("origin/feature/prototype"),
        QStringLiteral("origin/hotfix/ui")
    });

    connect(ui->editBranchSearch, &QLineEdit::textChanged, this, [this]() { applyFilter(); });
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);

    auto acceptSelection = [this]() {
        if (selectedBranch().isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未选择分支"),
                                     QStringLiteral("请先选择一个分支，再执行切换。"));
            return;
        }
        accept();
    };

    connect(ui->buttonSwitch, &QPushButton::clicked, this, acceptSelection);
    connect(ui->listLocalBranches, &QListWidget::itemDoubleClicked, this, [acceptSelection](QListWidgetItem *) {
        acceptSelection();
    });
    connect(ui->listRemoteBranches, &QListWidget::itemDoubleClicked, this, [acceptSelection](QListWidgetItem *) {
        acceptSelection();
    });
}

BranchDialog::~BranchDialog()
{
    delete ui;
}

QString BranchDialog::selectedBranch() const
{
    QListWidgetItem *item = ui->listLocalBranches->currentItem();
    if (!item) {
        item = ui->listRemoteBranches->currentItem();
    }
    if (!item) {
        return QString();
    }

    QString text = item->text();
    text.remove(QStringLiteral("● "));
    if (text.startsWith(QStringLiteral("origin/"))) {
        text = text.mid(QStringLiteral("origin/").size());
    }
    return text.trimmed();
}

void BranchDialog::applyFilter()
{
    const QString keyword = ui->editBranchSearch->text().trimmed();
    auto filterList = [&keyword](QListWidget *list) {
        for (int row = 0; row < list->count(); ++row) {
            QListWidgetItem *item = list->item(row);
            const bool visible = keyword.isEmpty()
                                 || item->text().contains(keyword, Qt::CaseInsensitive);
            item->setHidden(!visible);
        }
    };

    filterList(ui->listLocalBranches);
    filterList(ui->listRemoteBranches);
}
