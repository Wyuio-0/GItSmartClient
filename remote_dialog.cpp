#include "remote_dialog.h"
#include "gitservice.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

RemoteDialog::RemoteDialog(const QString &repoPath, QWidget *parent)
    : QDialog(parent)
    , m_repoPath(repoPath)
    , m_remoteList(nullptr)
    , m_addButton(nullptr)
    , m_removeButton(nullptr)
{
    setWindowTitle(QStringLiteral("远端仓库管理"));
    resize(500, 320);

    auto *layout = new QVBoxLayout(this);

    auto *label = new QLabel(QStringLiteral("远端仓库列表："), this);
    layout->addWidget(label);

    m_remoteList = new QListWidget(this);
    layout->addWidget(m_remoteList);

    auto *btnLayout = new QHBoxLayout();
    m_addButton = new QPushButton(QStringLiteral("添加远端"), this);
    m_removeButton = new QPushButton(QStringLiteral("删除远端"), this);
    btnLayout->addStretch();
    btnLayout->addWidget(m_addButton);
    btnLayout->addWidget(m_removeButton);
    layout->addLayout(btnLayout);

    connect(m_addButton, &QPushButton::clicked, this, &RemoteDialog::onAddRemote);
    connect(m_removeButton, &QPushButton::clicked, this, &RemoteDialog::onRemoveRemote);

    refreshRemoteList();
}

void RemoteDialog::onAddRemote()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this,
                                                QStringLiteral("添加远端"),
                                                QStringLiteral("远端名称（如 origin）："),
                                                QLineEdit::Normal,
                                                QString(),
                                                &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }

    const QString url = QInputDialog::getText(this,
                                               QStringLiteral("添加远端"),
                                               QStringLiteral("远端 URL："),
                                               QLineEdit::Normal,
                                               QString(),
                                               &ok);
    if (!ok || url.trimmed().isEmpty()) {
        return;
    }

    const GitService::Result result = GitService::addRemote(m_repoPath, name.trimmed(), url.trimmed());
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("添加失败"),
                             QStringLiteral("git remote add 执行失败：\n%1").arg(result.standardError));
        return;
    }

    refreshRemoteList();
}

void RemoteDialog::onRemoveRemote()
{
    const auto *item = m_remoteList->currentItem();
    if (item == nullptr) {
        QMessageBox::information(this,
                                 QStringLiteral("未选择远端"),
                                 QStringLiteral("请先选择一个要删除的远端仓库。"));
        return;
    }

    const QString name = item->text().section(QLatin1Char(' '), 0, 0);

    const QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除远端「%1」吗？此操作不可撤销。").arg(name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    const GitService::Result result = GitService::removeRemote(m_repoPath, name);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("删除失败"),
                             QStringLiteral("git remote remove 执行失败：\n%1").arg(result.standardError));
        return;
    }

    refreshRemoteList();
}

void RemoteDialog::refreshRemoteList()
{
    m_remoteList->clear();

    QVector<GitService::RemoteInfo> remotes;
    QString errorHint;
    const GitService::Result result = GitService::listRemotes(m_repoPath, &remotes, &errorHint);

    if (!result.success) {
        m_remoteList->addItem(QStringLiteral("（无法获取远端列表：%1）").arg(errorHint));
        return;
    }

    if (remotes.isEmpty()) {
        m_remoteList->addItem(QStringLiteral("（当前没有远端仓库）"));
        return;
    }

    for (const auto &r : remotes) {
        QString label = QStringLiteral("%1  →  fetch: %2  push: %3")
                            .arg(r.name, r.fetchUrl.isEmpty() ? QStringLiteral("-") : r.fetchUrl,
                                 r.pushUrl.isEmpty() ? QStringLiteral("-") : r.pushUrl);
        m_remoteList->addItem(label);
    }
}
