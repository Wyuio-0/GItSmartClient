#include "mainwindow.h"

#include "ai_helper.h"         // askAI() 和 getAIApiUrl/getAIApiKey/getAIModel 函数
#include "ai_settings_dialog.h" // AI 设置弹窗
#include "branch_dialog.h"      // 切换分支弹窗
#include "clone_dialog.h"       // 克隆仓库弹窗
#include "help_dialog.h"        // 帮助弹窗
#include "preferences_dialog.h" // 偏好设置弹窗
#include "ui_mainwindow.h"      // Qt Designer 自动生成的主窗口 UI 类

#include <QAction>
#include <QCursor>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidgetItem>

namespace {
constexpr int FileNameRole = Qt::UserRole;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_remoteAction(nullptr)
    , m_refreshButton(nullptr)
    , m_branchLabel(nullptr)
    , m_repoLabel(nullptr)
    , m_statsLabel(nullptr)
    , m_operationLabel(nullptr)
{
    ui->setupUi(this);
    resize(1280, 820);

    m_remoteAction = new QAction(QStringLiteral("Remote"), this);
    ui->toolBarMain->insertAction(ui->actionPush, m_remoteAction);
    ui->actionSwitchBranch->setText(QStringLiteral("Branch"));

    m_refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    auto *filesFooter = new QWidget(this);
    auto *filesFooterLayout = new QHBoxLayout(filesFooter);
    filesFooterLayout->setContentsMargins(0, 0, 0, 0);
    filesFooterLayout->setSpacing(8);
    ui->verticalLayoutFiles->removeWidget(ui->labelUncommittedCount);
    ui->labelUncommittedCount->setParent(filesFooter);
    filesFooterLayout->addWidget(ui->labelUncommittedCount);
    filesFooterLayout->addStretch();
    filesFooterLayout->addWidget(m_refreshButton);
    ui->verticalLayoutFiles->addWidget(filesFooter);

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
    m_remoteNames = {
        QStringLiteral("origin")
    };
    m_remoteBranches = {
        QStringLiteral("origin/main"),
        QStringLiteral("origin/feature/prototype"),
        QStringLiteral("origin/release/v2.0"),
        QStringLiteral("origin/hotfix/ui")
    };
    m_hasUpstreamBinding = false;

    m_files = {
        {QStringLiteral("mainwindow.cpp"), FileState::Modified, true, false,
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
    connect(m_remoteAction, &QAction::triggered, this, &MainWindow::openRemoteMenu);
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
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::refreshWorkspaceStatusPrototype);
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

    // ── AI 生成提交信息 ──
    connect(ui->buttonGenerateMessage, &QPushButton::clicked, this, [this]() {
        if (selectedModifiedCount() == 0) {
            refreshStatusBar(QStringLiteral("请先选中要提交的文件"));
            return;
        }

        QStringList selectedFiles;
        for (const FileEntry &entry : std::as_const(m_files)) {
            if (entry.selectable && entry.selected) {
                selectedFiles << entry.name;
            }
        }

        QString apiUrl = getAIApiUrl();
        QString apiKey = getAIApiKey();
        QString model  = getAIModel();

        if (apiUrl.isEmpty() || apiKey.isEmpty()) {
            QMessageBox::information(this,
                QStringLiteral("AI 未配置"),
                QStringLiteral("请先在 设置 → AI 设置 中填写 API 信息并保存。"));
            return;
        }

        QString fileDetails;
        for (const FileEntry &entry : std::as_const(m_files)) {
            if (entry.selectable && entry.selected) {
                fileDetails += QStringLiteral("文件: %1 (%2)\n内容:\n%3\n\n")
                    .arg(entry.name,
                         entry.state == FileState::Modified ? "已修改" :
                         entry.state == FileState::Untracked ? "未跟踪" : "无变更",
                         getFileDiff(entry.name));
            }
        }

        QString prompt = QStringLiteral(
            "你是一个 Git 提交信息生成助手。\n"
            "根据以下文件变更内容，生成一条符合 Conventional Commits 规范的提交信息。\n"
            "格式: <type>(<scope>): <description>\n"
            "type 可选: feat, fix, docs, style, refactor, test, chore, perf\n"
            "用中文描述。\n"
            "只输出一行提交信息，不要多余的文字、不要解释、不要对话。\n\n"
            "%1")
            .arg(fileDetails);

        refreshStatusBar(QStringLiteral("AI 生成中..."));

        QString result = askAI(apiUrl, apiKey, model, prompt);

        if (result.isEmpty()) {
            QMessageBox::warning(this,
                QStringLiteral("生成失败"),
                QStringLiteral("AI 调用失败，请检查网络和 AI 设置。"));
            refreshStatusBar(QStringLiteral("AI 生成失败"));
        } else {
            ui->editCommitMessage->setText(result);
            refreshStatusBar(QStringLiteral("AI 提交信息已生成"));
        }
    });

    // ── AI 代码审查 ──
    QAction *actReviewCode = new QAction(QStringLiteral("AI 审查"), this);
    ui->toolBarMain->addAction(actReviewCode);

    connect(actReviewCode, &QAction::triggered, this, [this]() {
        if (selectedModifiedCount() == 0) {
            refreshStatusBar(QStringLiteral("请先选中要审查的文件"));
            return;
        }

        QString fileDetails;
        for (const FileEntry &entry : std::as_const(m_files)) {
            if (entry.selectable && entry.selected) {
                fileDetails += QStringLiteral("文件: %1\n内容:\n%2\n\n")
                    .arg(entry.name, getFileDiff(entry.name));
            }
        }

        QString apiUrl = getAIApiUrl();
        QString apiKey = getAIApiKey();
        QString model  = getAIModel();

        if (apiUrl.isEmpty() || apiKey.isEmpty()) {
            QMessageBox::information(this, "AI 未配置",
                "请先在 设置 → AI 设置 中填写 API 信息并保存。");
            return;
        }

        QString prompt = QStringLiteral(
            "你是一个代码审查助手。审查以下代码，检查：\n"
            "1. 遗留调试代码（TODO、FIXME、注释掉的代码）\n"
            "2. 安全风险（硬编码密码、SQL注入等）\n"
            "3. 逻辑错误（空指针、数组越界等）\n"
            "4. 性能问题\n"
            "5. 代码风格\n\n"
            "按格式输出：\n"
            "[CRITICAL] 问题描述\n[WARNING] 问题描述\n[SUGGESTION] 问题描述\n\n"
            "%1")
            .arg(fileDetails);

        refreshStatusBar(QStringLiteral("AI 审查中..."));

        QString result = askAI(apiUrl, apiKey, model, prompt);

        if (result.isEmpty()) {
            QMessageBox::warning(this, "审查失败",
                "AI 调用失败，请检查网络和 AI 设置。");
            refreshStatusBar(QStringLiteral("AI 审查失败"));
        } else {
            QMessageBox::information(this, "AI 代码审查结果", result);
            refreshStatusBar(QStringLiteral("AI 代码审查完成"));
        }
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
            const bool shouldMarkClean = entry.state == FileState::Modified && entry.selected;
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

void MainWindow::refreshWorkspaceStatusPrototype()
{
    if (ui->stackedMain->currentWidget() != ui->pageWorkspace) {
        QMessageBox::information(this,
                                 QStringLiteral("尚未打开仓库"),
                                 QStringLiteral("请先打开或克隆一个仓库，再刷新文件状态。"));
        return;
    }

    m_files = {
        {QStringLiteral("mainwindow.cpp"), FileState::Modified, true, false,
         QStringLiteral("#include \"mainwindow.h\"\n\nvoid MainWindow::refreshWorkspaceStatusPrototype()\n{\n    // refresh prototype state\n}\n")},
        {QStringLiteral("gitservice.cpp"), FileState::Modified, true, false,
         QStringLiteral("void GitService::refreshStatus()\n{\n    // todo: rescan working tree\n}\n")},
        {QStringLiteral("branch_dialog.cpp"), FileState::Modified, true, false,
         QStringLiteral("#include \"branch_dialog.h\"\n\nvoid syncRemoteBranches()\n{\n    // prototype refresh result\n}\n")},
        {QStringLiteral("README.md"), FileState::Untracked, false, false,
         QStringLiteral("# Git 智能客户端\n\nrefresh 后仍然保持未跟踪状态。\n")},
        {QStringLiteral("config.h"), FileState::Clean, false, false,
         QStringLiteral("#pragma once\n\n#define APP_NAME \"GitClient\"\n")}
    };

    refreshFileList();
    refreshCommitPanelState();
    showHistoryView();

    int modifiedCount = 0;
    for (const FileEntry &entry : std::as_const(m_files)) {
        if (entry.state == FileState::Modified) {
            ++modifiedCount;
        }
    }

    refreshStatusBar(QStringLiteral("已刷新文件状态，检测到 %1 个已修改文件").arg(modifiedCount));
}

void MainWindow::openRemoteMenu()
{
    if (ui->stackedMain->currentWidget() != ui->pageWorkspace) {
        QMessageBox::information(this,
                                 QStringLiteral("尚未打开仓库"),
                                 QStringLiteral("请先打开或克隆一个仓库，再管理远端仓库。"));
        return;
    }

    QMenu menu(this);
    QAction *addRemoteAction = menu.addAction(QStringLiteral("添加远端仓库"));
    QAction *bindRemoteBranchAction = menu.addAction(QStringLiteral("绑定远端分支"));
    QAction *removeRemoteAction = menu.addAction(QStringLiteral("删除远端关联"));

    QWidget *remoteButton = ui->toolBarMain->widgetForAction(m_remoteAction);
    const QPoint menuPos = remoteButton
                               ? remoteButton->mapToGlobal(QPoint(0, remoteButton->height()))
                               : QCursor::pos();
    QAction *selectedAction = menu.exec(menuPos);

    if (selectedAction == addRemoteAction) {
        addRemotePrototype();
    } else if (selectedAction == bindRemoteBranchAction) {
        bindRemoteBranchPrototype();
    } else if (selectedAction == removeRemoteAction) {
        removeRemotePrototype();
    }
}

void MainWindow::addRemotePrototype()
{
    bool nameConfirmed = false;
    const QString remoteName = QInputDialog::getText(this,
                                                     QStringLiteral("添加远端仓库"),
                                                     QStringLiteral("请输入远端名称："),
                                                     QLineEdit::Normal,
                                                     QStringLiteral("origin"),
                                                     &nameConfirmed)
                                   .trimmed();
    if (!nameConfirmed || remoteName.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消添加远端仓库"));
        return;
    }

    if (m_remoteNames.contains(remoteName, Qt::CaseInsensitive)) {
        QMessageBox::information(this,
                                 QStringLiteral("远端已存在"),
                                 QStringLiteral("远端 %1 已存在，请使用其他名称。").arg(remoteName));
        refreshStatusBar(QStringLiteral("添加失败：远端 %1 已存在").arg(remoteName));
        return;
    }

    bool urlConfirmed = false;
    const QString remoteUrl = QInputDialog::getText(this,
                                                    QStringLiteral("添加远端仓库"),
                                                    QStringLiteral("请输入远端地址："),
                                                    QLineEdit::Normal,
                                                    QStringLiteral("https://example.com/team/repo.git"),
                                                    &urlConfirmed)
                                  .trimmed();
    if (!urlConfirmed || remoteUrl.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消添加远端仓库"));
        return;
    }

    m_remoteNames << remoteName;
    m_remoteBranches << QStringLiteral("%1/main").arg(remoteName);
    m_remoteBranches << QStringLiteral("%1/dev").arg(remoteName);

    refreshStatusBar(QStringLiteral("已添加远端 %1 -> %2（原型模拟）").arg(remoteName, remoteUrl));
}

void MainWindow::removeRemotePrototype()
{
    if (m_remoteNames.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("无远端可删"),
                                 QStringLiteral("当前仓库还没有可删除的远端关联。"));
        refreshStatusBar(QStringLiteral("删除失败：当前没有远端关联"));
        return;
    }

    bool confirmed = false;
    const QString remoteName = QInputDialog::getItem(this,
                                                     QStringLiteral("删除远端关联"),
                                                     QStringLiteral("请选择要删除的远端："),
                                                     m_remoteNames,
                                                     0,
                                                     false,
                                                     &confirmed);
    if (!confirmed || remoteName.trimmed().isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消删除远端关联"));
        return;
    }

    m_remoteNames.removeAll(remoteName);
    for (int index = m_remoteBranches.size() - 1; index >= 0; --index) {
        if (m_remoteBranches.at(index).startsWith(remoteName + QStringLiteral("/"))) {
            m_remoteBranches.removeAt(index);
        }
    }

    if (m_boundRemoteBranch.startsWith(remoteName + QStringLiteral("/"))) {
        m_boundRemoteBranch.clear();
        m_hasUpstreamBinding = false;
    }

    refreshStatusBar(QStringLiteral("已删除远端 %1（原型模拟）").arg(remoteName));
}

bool MainWindow::bindRemoteBranchPrototype()
{
    if (m_remoteNames.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("缺少远端仓库"),
                                 QStringLiteral("当前仓库还没有远端仓库，请先添加远端仓库。"));
        refreshStatusBar(QStringLiteral("绑定失败：当前没有远端仓库"));
        return false;
    }

    bool remoteConfirmed = false;
    const QString remoteName = QInputDialog::getItem(this,
                                                     QStringLiteral("绑定远端分支"),
                                                     QStringLiteral("请选择远端仓库："),
                                                     m_remoteNames,
                                                     0,
                                                     false,
                                                     &remoteConfirmed);
    if (!remoteConfirmed || remoteName.trimmed().isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消绑定远端分支"));
        return false;
    }

    QStringList branchChoices;
    for (const QString &remoteBranch : std::as_const(m_remoteBranches)) {
        const QString prefix = remoteName + QStringLiteral("/");
        if (remoteBranch.startsWith(prefix)) {
            branchChoices << remoteBranch.mid(prefix.size());
        }
    }

    if (branchChoices.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("缺少远端分支"),
                                 QStringLiteral("远端 %1 当前没有可绑定的分支。").arg(remoteName));
        refreshStatusBar(QStringLiteral("绑定失败：远端 %1 没有可用分支").arg(remoteName));
        return false;
    }

    bool branchConfirmed = false;
    const QString branchName = QInputDialog::getItem(this,
                                                     QStringLiteral("绑定远端分支"),
                                                     QStringLiteral("请选择 %1 的远端分支：").arg(remoteName),
                                                     branchChoices,
                                                     0,
                                                     false,
                                                     &branchConfirmed);
    if (!branchConfirmed || branchName.trimmed().isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消绑定远端分支"));
        return false;
    }

    m_boundRemoteBranch = QStringLiteral("%1/%2").arg(remoteName, branchName);
    m_hasUpstreamBinding = true;
    refreshStatusBar(QStringLiteral("已将本地分支 %1 绑定到 %2（原型模拟）").arg(m_currentBranch, m_boundRemoteBranch));
    return true;
}

bool MainWindow::ensureRemoteBranchBinding()
{
    if (m_hasUpstreamBinding) {
        return true;
    }

    if (!bindRemoteBranchPrototype()) {
        refreshStatusBar(QStringLiteral("提交已取消：当前分支未绑定远端分支"));
        return false;
    }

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
        refreshStatusBar(QStringLiteral("%1 当前没有可提交的修改").arg(entry.name));
        return;
    }

    entry.selected = !entry.selected;
    refreshFileList();
    refreshCommitPanelState();
    refreshStatusBar(QStringLiteral("%1 已%2").arg(entry.name, entry.selected ? QStringLiteral("选中") : QStringLiteral("取消选中")));
}

QString MainWindow::formatFileEntryText(const FileEntry &entry) const
{
    switch (entry.state) {
    case FileState::Modified:
        return QStringLiteral("%1 %2  已修改")
            .arg(entry.selected ? QStringLiteral("[x]") : QStringLiteral("[ ]"), entry.name);
    case FileState::Untracked:
        return QStringLiteral("    %1  未跟踪").arg(entry.name);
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
