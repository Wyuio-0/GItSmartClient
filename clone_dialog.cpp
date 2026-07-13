#include "clone_dialog.h"
#include "ui_clone_dialog.h"

#include "gitservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QString>

CloneDialog::CloneDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::CloneDialog)
{
    ui->setupUi(this);
    ui->editRemoteUrl->clear();
    ui->editLocalPath->clear();
    ui->labelProgress->setText(QStringLiteral("等待开始克隆"));

    connect(ui->buttonBrowse, &QPushButton::clicked, this, &CloneDialog::onBrowseClicked);
    connect(ui->buttonClone, &QPushButton::clicked, this, &CloneDialog::onCloneClicked);
    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

CloneDialog::~CloneDialog()
{
    delete ui;
}

QString CloneDialog::localPath() const
{
    return ui->editLocalPath->text().trimmed();
}

QString CloneDialog::repositoryUrl() const
{
    return ui->editRemoteUrl->text().trimmed();
}

QString CloneDialog::errorMessage() const
{
    return m_errorMessage;
}

void CloneDialog::onBrowseClicked()
{
    const QString directory = QFileDialog::getExistingDirectory(this,
                                                                QStringLiteral("选择本地目录"),
                                                                QString());
    if (!directory.isEmpty()) {
        ui->editLocalPath->setText(directory);
    }
}

void CloneDialog::onCloneClicked()
{
    const QString url = repositoryUrl();
    const QString target = localPath();

    if (url.isEmpty()) {
        m_errorMessage = QStringLiteral("请先填写远程仓库 URL。");
        QMessageBox::warning(this, QStringLiteral("参数不完整"), m_errorMessage);
        ui->labelProgress->setText(m_errorMessage);
        return;
    }

    if (target.isEmpty()) {
        m_errorMessage = QStringLiteral("请先填写本地存放目录。");
        QMessageBox::warning(this, QStringLiteral("参数不完整"), m_errorMessage);
        ui->labelProgress->setText(m_errorMessage);
        return;
    }

    if (!GitService::isGitAvailable()) {
        m_errorMessage = QStringLiteral("未检测到系统已安装的 Git 可执行文件，请先安装 Git。");
        QMessageBox::warning(this, QStringLiteral("未检测到 Git"), m_errorMessage);
        ui->labelProgress->setText(m_errorMessage);
        return;
    }

    const QFileInfo targetInfo(target);
    if (targetInfo.exists() && !targetInfo.isDir()) {
        m_errorMessage = QStringLiteral("目标路径已存在且不是目录：%1。").arg(target);
        QMessageBox::warning(this, QStringLiteral("无法克隆"), m_errorMessage);
        ui->labelProgress->setText(m_errorMessage);
        return;
    }

    if (targetInfo.exists() && targetInfo.isDir()) {
        const QDir dir(target);
        if (!dir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()) {
            m_errorMessage = QStringLiteral("目标目录不为空：%1。请选择空目录或不存在的目录。").arg(target);
            QMessageBox::warning(this, QStringLiteral("无法克隆"), m_errorMessage);
            ui->labelProgress->setText(m_errorMessage);
            return;
        }
    }

    ui->buttonClone->setEnabled(false);
    ui->buttonCancel->setEnabled(false);
    ui->labelProgress->setText(QStringLiteral("正在克隆 %1 …").arg(url));

    QCoreApplication::processEvents();

    GitService service;
    // 克隆可能耗时较久（大仓库 / 慢网络），使用 10 分钟超时，避免被默认 30 秒杀掉。
    const GitService::Result result = service.runGitCommand(QString(),
                                                             QStringList{
                                                                 QStringLiteral("clone"),
                                                                 url,
                                                                 target
                                                             },
                                                             600000);

    ui->buttonClone->setEnabled(true);
    ui->buttonCancel->setEnabled(true);

    if (result.success) {
        m_errorMessage.clear();
        ui->labelProgress->setText(QStringLiteral("克隆完成：%1").arg(target));
        QMessageBox::information(this,
                                 QStringLiteral("克隆完成"),
                                 QStringLiteral("已成功克隆到：\n%1").arg(target));
        accept();
        return;
    }

    m_errorMessage = result.standardError.trimmed().isEmpty()
                         ? result.standardOutput.trimmed()
                         : result.standardError.trimmed();
    if (m_errorMessage.isEmpty()) {
        m_errorMessage = QStringLiteral("git clone 执行失败，但未返回错误信息。");
    }

    ui->labelProgress->setText(QStringLiteral("克隆失败：%1").arg(m_errorMessage));
    QMessageBox::warning(this,
                         QStringLiteral("克隆失败"),
                         QStringLiteral("执行 git clone 时发生错误：\n%1").arg(m_errorMessage));
}
