#include "mainwindow.h"

#include "ai_settings_dialog.h"
#include "branch_dialog.h"
#include "clone_dialog.h"
#include "help_dialog.h"
#include "preferences_dialog.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QInputDialog>
#include <QLabel>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QTreeWidgetItem>

namespace {
constexpr int FileNameRole = Qt::UserRole;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_branchLabel(nullptr)
    , m_repoLabel(nullptr)
    , m_statsLabel(nullptr)
    , m_operationLabel(nullptr)
{
    ui->setupUi(this);
    resize(1280, 820);

    setupPrototypeData();
    setupStatusBar();
    populateHistoryView();
    setupConnections();
    switchToWelcomeState();

    ui->splitterMain->setSizes({420, 780});
    ui->frameCommitBar->setVisible(false);
    refreshFileList();
    refreshCommitPanelState();
    refreshStatusBar();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupPrototypeData()
{
    m_currentBranch = QStringLiteral("main");
    m_currentRepoPath = QString();
    m_operationState = QStringLiteral("未打开仓库");
    m_boundRemoteBranch.clear();
    m_remoteBranches = {
        QStringLiteral("origin/main"),
        QStringLiteral("origin/feature/prototype"),
        QStringLiteral("origin/release/v2.0"),
        QStringLiteral("origin/hotfix/ui")
    };
    m_hasUpstreamBinding = false;

    m_files = {
        {QStringLiteral("mainwindow.cpp"), FileState::Modified, true, true,
         QStringLiteral("#include \"mainwindow.h\"\n\nvoid MainWindow::setupPrototypeData()\n{\n    // prototype state\n}\n")},
        {QStringLiteral("gitservice.cpp"), FileState::Modified, true, false,
         QStringLiteral("void GitService::refreshStatus()\n{\n    // todo: integrate real git logic\n}\n")},
        {QStringLiteral("README.md"), FileState::Untracked, false, false,
         QStringLiteral("# Git 智能客户端\n\n当前为原型界面，尚未接入真实 Git 能力。\n")},
        {QStringLiteral("config.h"), FileState::Clean, false, false,
         QStringLiteral("#pragma once\n\n#define APP_NAME \"GitClient\"\n")},
        {QStringLiteral("branch_dialog.cpp"), FileState::Clean, false, false,
         QStringLiteral("#include \"branch_dialog.h\"\n\n// prototype dialog implementation\n")}
    };
}

void MainWindow::setupConnections()
{
    connect(ui->actionOpenRepository, &QAction::triggered, this, &MainWindow::openRepositoryPrototype);
    connect(ui->actionCloneRepository, &QAction::triggered, this, &MainWindow::cloneRepositoryPrototype);
    connect(ui->actionExitApp, &QAction::triggered, this, &QWidget::close);
    connect(ui->actionSwitchBranch, &QAction::triggered, this, &MainWindow::openBranchDialog);
    connect(ui->actionPush, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("Push 功能暂未接入，当前为原型模式"));
    });
    connect(ui->actionFetch, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("Fetch 功能暂未接入，当前为原型模式"));
    });
    connect(ui->actionPull, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("Pull 功能暂未接入，当前为原型模式"));
    });
    connect(ui->actionAiSettings, &QAction::triggered, this, &MainWindow::openAiSettingsDialog);
    connect(ui->actionPreferences, &QAction::triggered, this, &MainWindow::openPreferencesDialog);
    connect(ui->actionHelpDocs, &QAction::triggered, this, &MainWindow::openHelpDialog);
    connect(ui->actionAbout, &QAction::triggered, this, [this]() {
        QMessageBox::about(this,
                           QStringLiteral("关于 Git 智能客户端"),
                           QStringLiteral("Git 智能客户端 v2.0 原型\n\n仅用于展示界面骨架与导航流程。"));
    });

    connect(ui->buttonOpenRepoWelcome, &QPushButton::clicked, this, &MainWindow::openRepositoryPrototype);
    connect(ui->buttonCloneRepoWelcome, &QPushButton::clicked, this, &MainWindow::cloneRepositoryPrototype);
    connect(ui->buttonClosePreview, &QPushButton::clicked, this, &MainWindow::showHistoryView);
    connect(ui->editFileSearch, &QLineEdit::textChanged, this, [this]() { refreshFileList(); });
    connect(ui->checkChangedOnly, &QCheckBox::toggled, this, [this]() { refreshFileList(); });
    connect(ui->listFiles, &QListWidget::itemClicked, this, &MainWindow::toggleFileSelection);
    connect(ui->listFiles, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = ui->listFiles->itemAt(pos);
        if (!item) {
            return;
        }

        QMenu menu(this);
        QAction *previewAction = menu.addAction(QStringLiteral("查看文件内容"));
        QAction *selectedAction = menu.exec(ui->listFiles->viewport()->mapToGlobal(pos));
        if (selectedAction == previewAction) {
            showFilePreview(item->data(FileNameRole).toString());
        }
    });

    connect(ui->buttonGenerateMessage, &QPushButton::clicked, this, [this]() {
        if (selectedModifiedCount() == 0) {
            return;
        }

        QStringList selectedFiles;
        for (const FileEntry &entry : std::as_const(m_files)) {
            if (entry.selectable && entry.selected) {
                selectedFiles << entry.name;
            }
        }

        ui->editCommitMessage->setText(
            QStringLiteral("feat(ui): 更新 %1 原型交互").arg(selectedFiles.join(QStringLiteral(", "))));
        refreshStatusBar(QStringLiteral("已生成占位提交说明"));
    });

    connect(ui->buttonCommit, &QPushButton::clicked, this, [this]() {
        if (selectedModifiedCount() == 0) {
            return;
        }

        if (ui->editCommitMessage->text().trimmed().isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("提交说明为空"),
                                 QStringLiteral("请先填写提交说明，再执行原型提交。"));
            return;
        }

        if (!ensureRemoteBranchBinding()) {
            return;
        }

        for (FileEntry &entry : m_files) {
            const bool shouldMarkClean = (entry.selectable && entry.selected) || entry.state == FileState::Untracked;
            if (shouldMarkClean) {
                entry.state = FileState::Clean;
                entry.selected = false;
                entry.selectable = false;
            }
        }

        auto *commitItem = new QTreeWidgetItem(QStringList()
                                               << QStringLiteral("* %1  %2")
                                                      .arg(QStringLiteral("n9p8q7r"))
                                                      .arg(ui->editCommitMessage->text().trimmed()));
        ui->treeHistory->insertTopLevelItem(0, commitItem);
        ui->treeHistory->setCurrentItem(commitItem);

        ui->editCommitMessage->clear();
        refreshFileList();
        refreshCommitPanelState();
        showHistoryView();
        refreshStatusBar(QStringLiteral("提交成功（原型模拟），已绑定 %1").arg(m_boundRemoteBranch));
    });
}

void MainWindow::setupStatusBar()
{
    m_branchLabel = new QLabel(this);
    m_repoLabel = new QLabel(this);
    m_statsLabel = new QLabel(this);
    m_operationLabel = new QLabel(this);

    statusBar()->addWidget(m_branchLabel);
    statusBar()->addWidget(m_repoLabel, 1);
    statusBar()->addPermanentWidget(m_statsLabel);
    statusBar()->addPermanentWidget(m_operationLabel);
}

void MainWindow::populateHistoryView()
{
    ui->treeHistory->clear();
    ui->treeHistory->setHeaderHidden(true);

    auto *latest = new QTreeWidgetItem(QStringList() << QStringLiteral("* a1b2c3d  初始化主窗口布局"));
    auto *feature = new QTreeWidgetItem(QStringList() << QStringLiteral("* e4f5g6h  增加右侧面板切换"));
    auto *child1 = new QTreeWidgetItem(QStringList() << QStringLiteral("* i7j8k9l  预留文件预览页"));
    auto *child2 = new QTreeWidgetItem(QStringList() << QStringLiteral("* m0n1o2p  补充提交区占位交互"));
    auto *legacy = new QTreeWidgetItem(QStringList() << QStringLiteral("* q3r4s5t  初始化工程"));

    feature->addChild(child1);
    feature->addChild(child2);

    ui->treeHistory->addTopLevelItem(latest);
    ui->treeHistory->addTopLevelItem(feature);
    ui->treeHistory->addTopLevelItem(legacy);
    ui->treeHistory->expandAll();
    ui->treeHistory->setCurrentItem(latest);
}

void MainWindow::switchToWelcomeState()
{
    ui->stackedMain->setCurrentWidget(ui->pageWelcome);
    ui->frameCommitBar->setVisible(false);
    showHistoryView();
    refreshCommitPanelState();
    refreshStatusBar(QStringLiteral("未打开仓库"));
}

void MainWindow::switchToRepositoryState(const QString &repoPath, const QString &branchName)
{
    setupPrototypeData();
    populateHistoryView();

    m_currentRepoPath = repoPath;
    m_currentBranch = branchName;

    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(true);
    ui->editFileSearch->clear();
    ui->checkChangedOnly->setChecked(false);
    ui->editCommitMessage->clear();

    refreshFileList();
    refreshCommitPanelState();
    showHistoryView();
    refreshStatusBar(QStringLiteral("原型仓库已载入"));
}

void MainWindow::showHistoryView()
{
    ui->stackedRightPanel->setCurrentWidget(ui->pageHistoryView);
}

void MainWindow::showFilePreview(const QString &fileName)
{
    const int fileIndex = findFileIndexByName(fileName);
    if (fileIndex < 0) {
        return;
    }

    const FileEntry &entry = m_files.at(fileIndex);
    ui->labelPreviewTitle->setText(QStringLiteral("文件内容 - %1").arg(entry.name));
    ui->plainTextFileContent->setPlainText(entry.preview);
    ui->stackedRightPanel->setCurrentWidget(ui->pageFilePreview);
    refreshStatusBar(QStringLiteral("正在预览 %1").arg(entry.name));
}

void MainWindow::refreshFileList()
{
    ui->listFiles->clear();

    const QString keyword = ui->editFileSearch->text().trimmed();
    const bool changedOnly = ui->checkChangedOnly->isChecked();

    for (const FileEntry &entry : std::as_const(m_files)) {
        if (!keyword.isEmpty() && !entry.name.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }

        if (changedOnly && entry.state != FileState::Modified) {
            continue;
        }

        auto *item = new QListWidgetItem(formatFileEntryText(entry));
        item->setData(FileNameRole, entry.name);
        ui->listFiles->addItem(item);
    }

    ui->labelUncommittedCount->setText(QStringLiteral("%1 个文件未提交").arg(changedFileCount()));
}

void MainWindow::refreshCommitPanelState()
{
    const bool enabled = ui->stackedMain->currentWidget() == ui->pageWorkspace && selectedModifiedCount() > 0;
    ui->editCommitMessage->setEnabled(enabled);
    ui->buttonGenerateMessage->setEnabled(enabled);
    ui->buttonCommit->setEnabled(enabled);
}

void MainWindow::refreshStatusBar(const QString &operationState)
{
    if (!operationState.isNull()) {
        m_operationState = operationState;
    }

    const bool hasRepo = !m_currentRepoPath.isEmpty() && ui->stackedMain->currentWidget() == ui->pageWorkspace;
    m_branchLabel->setText(hasRepo ? QStringLiteral("当前分支: %1").arg(m_currentBranch)
                                   : QStringLiteral("当前分支: -"));
    m_repoLabel->setText(hasRepo ? QStringLiteral("仓库: %1").arg(m_currentRepoPath)
                                 : QStringLiteral("仓库: 未打开仓库"));
    m_statsLabel->setText(hasRepo ? QStringLiteral("↑%1 ↓0").arg(changedFileCount())
                                  : QStringLiteral("↑0 ↓0"));
    m_operationLabel->setText(QStringLiteral("状态: %1").arg(m_operationState));
}

void MainWindow::openRepositoryPrototype()
{
    const QString repoPath = QFileDialog::getExistingDirectory(this,
                                                               QStringLiteral("选择本地仓库目录"),
                                                               QStringLiteral("D:/project/demo"));
    if (repoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消打开仓库"));
        return;
    }

    switchToRepositoryState(repoPath, QStringLiteral("main"));
}

void MainWindow::cloneRepositoryPrototype()
{
    CloneDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("已取消克隆仓库"));
        return;
    }

    const QString repoPath = dialog.localPath().isEmpty()
                                 ? QStringLiteral("D:/project/demo")
                                 : dialog.localPath();
    switchToRepositoryState(repoPath, QStringLiteral("main"));
}

void MainWindow::openBranchDialog()
{
    if (ui->stackedMain->currentWidget() != ui->pageWorkspace) {
        QMessageBox::information(this,
                                 QStringLiteral("尚未打开仓库"),
                                 QStringLiteral("请先打开或克隆一个仓库，再切换分支。"));
        return;
    }

    BranchDialog dialog(m_currentBranch, this);
    if (dialog.exec() != QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("已取消切换分支"));
        return;
    }

    m_currentBranch = dialog.selectedBranch();
    m_hasUpstreamBinding = false;
    m_boundRemoteBranch.clear();
    refreshStatusBar(QStringLiteral("已切换到分支 %1（原型模拟）").arg(m_currentBranch));
}

void MainWindow::openAiSettingsDialog()
{
    AiSettingsDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("AI 设置已保存（原型）"));
    }
}

void MainWindow::openPreferencesDialog()
{
    PreferencesDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("偏好设置已应用（原型）"));
    }
}

void MainWindow::openHelpDialog()
{
    HelpDialog dialog(this);
    dialog.exec();
    refreshStatusBar(QStringLiteral("已查看使用文档"));
}

bool MainWindow::ensureRemoteBranchBinding()
{
    if (m_hasUpstreamBinding) {
        return true;
    }

    bool confirmed = false;
    const QString remoteBranch = QInputDialog::getItem(this,
                                                       QStringLiteral("绑定远端分支"),
                                                       QStringLiteral("当前分支 %1 尚未绑定远端分支，请选择一个远端分支：")
                                                           .arg(m_currentBranch),
                                                       m_remoteBranches,
                                                       0,
                                                       false,
                                                       &confirmed);

    if (!confirmed || remoteBranch.trimmed().isEmpty()) {
        refreshStatusBar(QStringLiteral("提交已取消：当前分支未绑定远端分支"));
        return false;
    }

    m_boundRemoteBranch = remoteBranch;
    m_hasUpstreamBinding = true;
    refreshStatusBar(QStringLiteral("已将 %1 绑定到 %2（原型模拟）").arg(m_currentBranch, m_boundRemoteBranch));
    return true;
}

void MainWindow::toggleFileSelection(QListWidgetItem *item)
{
    const QString fileName = item->data(FileNameRole).toString();
    const int fileIndex = findFileIndexByName(fileName);
    if (fileIndex < 0) {
        return;
    }

    FileEntry &entry = m_files[fileIndex];
    if (!entry.selectable) {
        refreshStatusBar(QStringLiteral("%1 当前不可加入待提交列表").arg(entry.name));
        return;
    }

    entry.selected = !entry.selected;
    refreshFileList();
    refreshCommitPanelState();
    refreshStatusBar(QStringLiteral("%1 已%2待提交").arg(entry.name, entry.selected ? QStringLiteral("加入") : QStringLiteral("移出")));
}

QString MainWindow::formatFileEntryText(const FileEntry &entry) const
{
    switch (entry.state) {
    case FileState::Modified:
        return QStringLiteral("%1 %2  已修改")
            .arg(entry.selected ? QStringLiteral("[x]") : QStringLiteral("[ ]"), entry.name);
    case FileState::Untracked:
        return QStringLiteral("[ ] %1  未跟踪").arg(entry.name);
    case FileState::Clean:
    default:
        return QStringLiteral("    %1  无变更").arg(entry.name);
    }
}

int MainWindow::findFileIndexByName(const QString &fileName) const
{
    for (int index = 0; index < m_files.size(); ++index) {
        if (m_files.at(index).name == fileName) {
            return index;
        }
    }

    return -1;
}

int MainWindow::selectedModifiedCount() const
{
    int count = 0;
    for (const FileEntry &entry : m_files) {
        if (entry.selectable && entry.selected && entry.state == FileState::Modified) {
            ++count;
        }
    }

    return count;
}

int MainWindow::changedFileCount() const
{
    int count = 0;
    for (const FileEntry &entry : m_files) {
        if (entry.state == FileState::Modified || entry.state == FileState::Untracked) {
            ++count;
        }
    }

    return count;
}
