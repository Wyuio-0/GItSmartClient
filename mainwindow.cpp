#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "ai_helper.h"
#include "ai_settings_dialog.h"
#include "branch_dialog.h"
#include "clone_dialog.h"
#include "commit_graph_delegate.h"
#include "conflict_resolve_dialog.h"
#include "conversational_git_dialog.h"
#include "semantic_diff_dialog.h"
#include "deco_bg.h"
#include "gitservice.h"
#include "help_dialog.h"
#include "lightbutton.h"
#include "merge_dialog.h"
#include "navbutton.h"
#include "background_dialog.h"
#include "remote_branch_dialog.h"
#include "remote_dialog.h"
#include "git_setup_dialog.h"

#include <QAction>
#include <QApplication>
#include <QBrush>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPoint>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStringList>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTreeWidgetItem>
#include <QTreeWidget>
#include <QUrl>
#include <QWindow>

namespace {
constexpr int PathColumn = 0;
constexpr int StatusColumn = 1;
constexpr int FullPathRole = Qt::UserRole;
constexpr int KindRole = Qt::UserRole + 1;   // "dir" / "file"
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_remoteAction(nullptr)
    , m_refreshButton(nullptr)
    , m_repoLabel(nullptr)
    , m_statsLabel(nullptr)
    , m_operationLabel(nullptr)
    , m_hasUpstreamBinding(false)
    , m_navBtnBranch(nullptr)
    , m_navBtnPush(nullptr)
    , m_navBtnFetch(nullptr)
    , m_navBtnPull(nullptr)
    , m_navBtnRemote(nullptr)
    , m_lightIndicator(nullptr)
    , m_welcomeLight(nullptr)
    , m_decoBg(nullptr)
    , m_workspaceHeader(nullptr)
    , m_headerBranchBadge(nullptr)
    , m_headerRepoPath(nullptr)
    , m_headerStats(nullptr)
    , m_branchLabel(nullptr)
    , m_debounceTimer(nullptr)
    , m_recentRepoList(nullptr)
    , m_graphView(nullptr)
    , m_progressBar(nullptr)
    , m_commitGraphDelegate(nullptr)
{
    ui->setupUi(this);

    // ── 启动时检测 Git 是否已安装 ──
    // 未安装时弹出引导对话框，用户安装后点击"重新检测"可通过。
    // 若用户选择"退出应用"，窗口将在事件循环启动后立即关闭。
    if (!GitService::isGitAvailable()) {
        GitSetupDialog dlg(GitSetupDialog::Startup, this);
        if (dlg.exec() != QDialog::Accepted) {
            // 用户选择退出 — 标记窗口稍后关闭
            QTimer::singleShot(0, this, &QWidget::close);
        }
    }

    // 切换 stackedMain 页面时自动调整窗口尺寸：欢迎页收缩、工作区恢复。
    connect(ui->stackedMain, &QStackedWidget::currentChanged,
            this, &MainWindow::adjustWindowForPage);

    // 新版界面：使用自绘的顶部标题栏 + 工具条 + 侧边栏，隐藏系统菜单栏与原生工具栏。
    // 相关 QAction 依旧保留并连接，供自绘按钮/弹出菜单触发。
    menuBar()->setVisible(false);
    ui->toolBarMain->setVisible(false);

    m_remoteAction = new QAction(QStringLiteral("Remote"), this);
    ui->toolBarMain->insertAction(ui->actionPush, m_remoteAction);
    ui->actionSwitchBranch->setText(QStringLiteral("Branch"));

    // 文件列表底部：未提交计数 + 刷新按钮，插入到提交卡片之前。
    m_refreshButton = new QPushButton(QStringLiteral("刷新"), this);
    auto *filesFooter = new QWidget(this);
    auto *filesFooterLayout = new QHBoxLayout(filesFooter);
    filesFooterLayout->setContentsMargins(0, 0, 0, 0);
    filesFooterLayout->setSpacing(8);
    const int countIndex = ui->verticalLayoutFiles->indexOf(ui->labelUncommittedCount);
    ui->verticalLayoutFiles->removeWidget(ui->labelUncommittedCount);
    ui->labelUncommittedCount->setParent(filesFooter);
    filesFooterLayout->addWidget(ui->labelUncommittedCount);
    filesFooterLayout->addStretch();
    filesFooterLayout->addWidget(m_refreshButton);
    ui->verticalLayoutFiles->insertWidget(countIndex < 0 ? 0 : countIndex, filesFooter);

    // 防抖计时器：避免频繁/连续的焦点变化导致重复刷新。
    m_debounceTimer = new QTimer(this);
    m_debounceTimer->setSingleShot(true);
    m_debounceTimer->setInterval(300);

    if (ui->treeFiles != nullptr) {
        ui->treeFiles->setColumnCount(2);
        ui->treeFiles->setHeaderLabels(QStringList{QStringLiteral("路径"), QStringLiteral("状态")});
        ui->treeFiles->setRootIsDecorated(true);
        // 交错行底色在磨砂玻璃卡片上显得浑浊，关闭以保持通透。
        ui->treeFiles->setAlternatingRowColors(false);
        ui->treeFiles->setUniformRowHeights(true);
        ui->treeFiles->setIconSize(QSize(16, 16));
        ui->treeFiles->header()->setSectionResizeMode(PathColumn, QHeaderView::Stretch);
        ui->treeFiles->header()->setSectionResizeMode(StatusColumn, QHeaderView::ResizeToContents);
    }

    // Progress bar in status bar for async operations
    m_progressBar = new QProgressBar(this);
    m_progressBar->setMaximumWidth(200);
    m_progressBar->setMaximumHeight(16);
    m_progressBar->setRange(0, 0); // indeterminate
    m_progressBar->setVisible(false);
    statusBar()->addPermanentWidget(m_progressBar);

    setupStatusBar();
    setupLightIndicator();
    setupDecoBackground();
    setupWelcomeContent();
    setupCustomToolbar();
    setupConnections();
    refreshFileTree();
    refreshStatusBar(QStringLiteral("未打开仓库"));

    ui->splitterMain->setSizes({300, 640, 300});
    ui->splitterMain->setStretchFactor(0, 0);
    ui->splitterMain->setStretchFactor(1, 1);
    ui->splitterMain->setStretchFactor(2, 0);
    ui->frameCommitBar->setVisible(false);

    // 启动即显示欢迎页，currentChanged 不会触发，手动收缩一次窗口。
    adjustWindowForPage(ui->stackedMain->currentIndex());

    // ── VSCode 风格提交图谱：为历史树装配自绘委托 ──
    if (ui->treeHistory != nullptr) {
        m_commitGraphDelegate = new CommitGraphDelegate(this);
        ui->treeHistory->setItemDelegate(m_commitGraphDelegate);
        ui->treeHistory->setHeaderHidden(true);
        ui->treeHistory->setRootIsDecorated(false);
        ui->treeHistory->setIndentation(0);
        ui->treeHistory->setUniformRowHeights(true);
        ui->treeHistory->setAlternatingRowColors(false);
        ui->treeHistory->setMouseTracking(true);            // 悬停高亮
        ui->treeHistory->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        ui->treeHistory->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(ui->treeHistory, &QTreeWidget::customContextMenuRequested,
                this, &MainWindow::onHistoryContextMenu);
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupConnections()
{
    connect(ui->actionOpenRepository, &QAction::triggered, this, &MainWindow::openRepositoryPrototype);
    connect(ui->actionInitRepository, &QAction::triggered, this, &MainWindow::initRepository);
    connect(ui->actionCloneRepository, &QAction::triggered, this, &MainWindow::cloneRepositoryPrototype);
    connect(ui->actionExitApp, &QAction::triggered, this, &QWidget::close);
    connect(ui->actionPush, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("Push：未打开仓库"));
            return;
        }
        const QString branch = GitService::getCurrentBranch(m_currentRepoPath);
        if (branch.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("无法推送"),
                                 QStringLiteral("当前不在任何分支上，无法推送。"));
            return;
        }

        // 获取远端列表
        QVector<GitService::RemoteInfo> remotes;
        QString errorHint;
        const GitService::Result listResult = GitService::listRemotes(
            m_currentRepoPath, &remotes, &errorHint);
        if (!listResult.success || remotes.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("没有远端仓库"),
                                 QStringLiteral("当前仓库没有配置远端，无法推送。\n"
                                                "请先通过 Remote 按钮添加远端仓库。"));
            return;
        }

        // 如果只有一个远端，直接用它；否则让用户选择
        QString remoteName = remotes.first().name;
        if (remotes.size() > 1) {
            QStringList names;
            for (const auto &r : remotes) {
                names.append(r.name);
            }
            bool ok = false;
            const QString selected = QInputDialog::getItem(
                this,
                QStringLiteral("选择远端"),
                QStringLiteral("请选择推送目标远端："),
                names,
                0,
                false,
                &ok);
            if (!ok || selected.isEmpty()) {
                return;
            }
            remoteName = selected;
        }

        // 让用户输入推送目标分支名（默认当前分支，可改为新分支名）
        bool ok = false;
        const QString targetBranch = QInputDialog::getText(
            this,
            QStringLiteral("推送目标分支"),
            QStringLiteral("推送到远端的分支名（输入新名称可创建新分支）："),
            QLineEdit::Normal,
            branch,
            &ok);
        if (!ok || targetBranch.trimmed().isEmpty()) {
            return;
        }

        // 如果目标分支名与当前分支不同，视为"创建新分支并推送"
        const bool isNewBranch = (targetBranch != branch);
        if (isNewBranch) {
            showBusyIndicator(QStringLiteral("正在创建本地分支 %1 ...").arg(targetBranch));
            const GitService::Result createResult = GitService::createBranch(
                m_currentRepoPath, targetBranch);
            hideBusyIndicator();
            if (!createResult.success) {
                QMessageBox::warning(this,
                                     QStringLiteral("创建分支失败"),
                                     QStringLiteral("创建本地分支「%1」失败：\n%2")
                                         .arg(targetBranch, createResult.standardError));
                refreshStatusBar(QStringLiteral("创建分支失败"));
                return;
            }
            // 切换到新分支
            GitService::switchBranch(m_currentRepoPath, targetBranch);
        }

        showBusyIndicator(QStringLiteral("正在推送到 %1/%2 ...").arg(remoteName, targetBranch));
        const GitService::Result result = GitService::pushBranch(
            m_currentRepoPath, remoteName, targetBranch);
        hideBusyIndicator();
        if (!result.success) {
            QMessageBox::warning(this,
                                 QStringLiteral("推送失败"),
                                 QStringLiteral("git push 执行失败：\n%1")
                                     .arg(result.standardError));
            refreshStatusBar(QStringLiteral("推送失败"));
            return;
        }

        QMessageBox::information(this,
                                 QStringLiteral("推送成功"),
                                 QStringLiteral("已将分支「%1」推送到远端「%2/%3」。")
                                     .arg(targetBranch, remoteName, targetBranch));
        refreshStatusBar(QStringLiteral("已推送：%1 → %2/%3").arg(targetBranch, remoteName, targetBranch));

        // 刷新文件树（分支已切换）
        if (isNewBranch) {
            onRefreshFileStatus();
        }
    });
    connect(ui->actionFetch, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("Fetch：未打开仓库"));
            return;
        }

        QVector<GitService::RemoteInfo> remotes;
        QString errorHint;
        const GitService::Result listResult = GitService::listRemotes(
            m_currentRepoPath, &remotes, &errorHint);
        if (!listResult.success || remotes.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("没有远端仓库"),
                                 QStringLiteral("当前仓库没有配置远端，无法获取更新。\n"
                                                "请先通过 Remote 按钮添加远端仓库。"));
            return;
        }

        QString remoteName;
        if (remotes.size() == 1) {
            remoteName = remotes.first().name;
        } else {
            RemoteBranchDialog dlg(m_currentRepoPath,
                                   QStringLiteral("选择远端 — Fetch"),
                                   this);
            if (dlg.exec() != QDialog::Accepted) {
                return;
            }
            const QString selected = dlg.selectedRemoteBranch();
            if (selected.isEmpty()) {
                return;
            }
            const int slashIdx = selected.indexOf(QLatin1Char('/'));
            remoteName = (slashIdx > 0) ? selected.left(slashIdx) : selected;
        }

        showBusyIndicator(QStringLiteral("正在从 %1 获取更新 ...").arg(remoteName));
        const GitService::Result result = GitService::fetchRemote(m_currentRepoPath, remoteName);
        hideBusyIndicator();
        if (!result.success) {
            QMessageBox::warning(this,
                                 QStringLiteral("获取更新失败"),
                                 QStringLiteral("git fetch 执行失败：\n%1")
                                     .arg(result.standardError));
            refreshStatusBar(QStringLiteral("Fetch 失败"));
            return;
        }

        QMessageBox::information(this,
                                 QStringLiteral("获取成功"),
                                 QStringLiteral("已从「%1」获取最新更新。\n"
                                                "远端分支信息已同步。").arg(remoteName));
        refreshStatusBar(QStringLiteral("已 Fetch：%1").arg(remoteName));
    });
    connect(m_remoteAction, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("远端管理：未打开仓库"));
            return;
        }
        RemoteDialog dialog(m_currentRepoPath, this);
        dialog.exec();
    });
    connect(ui->actionSwitchBranch, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("分支切换：未打开仓库"));
            return;
        }
        BranchDialog dialog(m_currentRepoPath, this);
        if (dialog.exec() == QDialog::Accepted) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已切换到分支"));
        }
    });
    connect(ui->actionMerge, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("合并：未打开仓库"));
            return;
        }

        if (GitService::isMergeInProgress(m_currentRepoPath)) {
            const QMessageBox::StandardButton reply = QMessageBox::question(
                this,
                QStringLiteral("存在未完成的合并"),
                QStringLiteral("检测到当前存在未完成的合并操作。\n"
                               "是否中止当前合并后再继续？"),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                const GitService::Result abortResult = GitService::abortMerge(m_currentRepoPath);
                if (!abortResult.success) {
                    QMessageBox::warning(this,
                                         QStringLiteral("中止合并失败"),
                                         QStringLiteral("git merge --abort 执行失败：\n%1")
                                             .arg(abortResult.standardError));
                    refreshStatusBar(QStringLiteral("中止合并失败"));
                    return;
                }
                QMessageBox::information(this,
                                         QStringLiteral("已中止"),
                                         QStringLiteral("已中止当前合并。"));
                onRefreshFileStatus();
            }
            return;
        }

        MergeDialog dialog(m_currentRepoPath, this);
        if (dialog.exec() != QDialog::Accepted) {
            refreshStatusBar(QStringLiteral("已取消合并"));
            return;
        }

        const QString branch = dialog.selectedBranch();
        if (branch.isEmpty()) {
            return;
        }

        const QString currentBranch = GitService::getCurrentBranch(m_currentRepoPath);
        if (!currentBranch.isEmpty() && branch == currentBranch) {
            QMessageBox::information(this,
                                     QStringLiteral("无需合并"),
                                     QStringLiteral("选中的分支就是当前分支，无需合并。"));
            return;
        }

        const GitService::Result result = GitService::mergeBranch(m_currentRepoPath, branch);
        if (!result.success) {
            QString errorMsg = result.standardError.trimmed();
            if (errorMsg.isEmpty()) {
                errorMsg = result.standardOutput.trimmed();
            }

            if (errorMsg.contains(QStringLiteral("CONFLICT"), Qt::CaseInsensitive)
                || errorMsg.contains(QStringLiteral("conflict"), Qt::CaseInsensitive)) {
                refreshStatusBar(QStringLiteral("合并冲突：%1").arg(branch));
                onRefreshFileStatus();
                const QMessageBox::StandardButton reply = QMessageBox::question(
                    this,
                    QStringLiteral("合并产生冲突"),
                    QStringLiteral("合并「%1」时产生了冲突。\n\n是否使用 AI 智能调解冲突？\n\n"
                                   "（选择否将手动解决冲突）").arg(branch),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::Yes);
                if (reply == QMessageBox::Yes) {
                    ConflictResolveDialog dlg(m_currentRepoPath, branch, this);
                    dlg.exec();
                    onRefreshFileStatus();
                }
                return;
            }

            QMessageBox::warning(this,
                                 QStringLiteral("合并失败"),
                                 QStringLiteral("git merge 执行失败：\n%1").arg(errorMsg));
            refreshStatusBar(QStringLiteral("合并失败：%1").arg(branch));
            return;
        }

        QMessageBox::information(this,
                                 QStringLiteral("合并成功"),
                                 QStringLiteral("已成功将分支「%1」合并到当前分支。")
                                     .arg(branch));
        refreshStatusBar(QStringLiteral("已合并：%1").arg(branch));
        onRefreshFileStatus();
    });
    connect(ui->actionPull, &QAction::triggered, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this,
                                     QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            refreshStatusBar(QStringLiteral("Pull：未打开仓库"));
            return;
        }

        if (GitService::isMergeInProgress(m_currentRepoPath)) {
            const QMessageBox::StandardButton reply = QMessageBox::question(
                this,
                QStringLiteral("存在未完成的合并"),
                QStringLiteral("检测到当前存在未完成的合并操作。\n"
                               "是否中止当前合并后再执行 Pull？"),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                const GitService::Result abortResult = GitService::abortMerge(m_currentRepoPath);
                if (!abortResult.success) {
                    QMessageBox::warning(this,
                                         QStringLiteral("中止合并失败"),
                                         QStringLiteral("git merge --abort 执行失败：\n%1")
                                             .arg(abortResult.standardError));
                    refreshStatusBar(QStringLiteral("中止合并失败"));
                    return;
                }
                QMessageBox::information(this,
                                         QStringLiteral("已中止"),
                                         QStringLiteral("已中止当前合并。"));
                onRefreshFileStatus();
            }
            return;
        }

        const QString currentBranch = GitService::getCurrentBranch(m_currentRepoPath);
        if (currentBranch.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("无法拉取"),
                                 QStringLiteral("当前不在任何分支上，无法执行 Pull。"));
            return;
        }

        QVector<GitService::RemoteInfo> remotes;
        QString errorHint;
        const GitService::Result listResult = GitService::listRemotes(
            m_currentRepoPath, &remotes, &errorHint);
        if (!listResult.success || remotes.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("没有远端仓库"),
                                 QStringLiteral("当前仓库没有配置远端，无法执行 Pull。\n"
                                                "请先通过 Remote 按钮添加远端仓库。"));
            return;
        }

        QString remoteName;
        QString remoteBranch;
        const QString upstream = GitService::getCurrentUpstream(m_currentRepoPath);

        if (!upstream.isEmpty()) {
            const int slashIdx = upstream.indexOf(QLatin1Char('/'));
            if (slashIdx > 0) {
                remoteName = upstream.left(slashIdx);
                remoteBranch = upstream.mid(slashIdx + 1);
            }
        }

        if (remoteName.isEmpty()) {
            RemoteBranchDialog dlg(m_currentRepoPath,
                                   QStringLiteral("选择远端分支 — Pull"),
                                   this);
            if (dlg.exec() != QDialog::Accepted) {
                refreshStatusBar(QStringLiteral("已取消 Pull"));
                return;
            }
            const QString selected = dlg.selectedRemoteBranch();
            if (selected.isEmpty()) {
                refreshStatusBar(QStringLiteral("已取消 Pull"));
                return;
            }
            const int slashIdx = selected.indexOf(QLatin1Char('/'));
            if (slashIdx > 0) {
                remoteName = selected.left(slashIdx);
                remoteBranch = selected.mid(slashIdx + 1);
            }
        }

        const QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            QStringLiteral("确认拉取"),
            QStringLiteral("确定要从「%1/%2」拉取更新到当前分支「%3」吗？")
                .arg(remoteName, remoteBranch, currentBranch),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            refreshStatusBar(QStringLiteral("已取消 Pull"));
            return;
        }

        refreshStatusBar(QStringLiteral("正在 Pull：%1/%2 ...").arg(remoteName, remoteBranch));
        showBusyIndicator(QStringLiteral("正在从 %1/%2 拉取 ...").arg(remoteName, remoteBranch));
        const GitService::Result result = GitService::pullBranch(
            m_currentRepoPath, remoteName, remoteBranch);
        hideBusyIndicator();

        if (!result.success) {
            QString errorMsg = result.standardError.trimmed();
            if (errorMsg.isEmpty()) {
                errorMsg = result.standardOutput.trimmed();
            }

            if (errorMsg.contains(QStringLiteral("CONFLICT"), Qt::CaseInsensitive)
                || errorMsg.contains(QStringLiteral("conflict"), Qt::CaseInsensitive)) {
                refreshStatusBar(QStringLiteral("Pull 冲突：%1/%2").arg(remoteName, remoteBranch));
                onRefreshFileStatus();
                const QMessageBox::StandardButton reply = QMessageBox::question(
                    this,
                    QStringLiteral("拉取产生冲突"),
                    QStringLiteral("从「%1/%2」拉取时产生了冲突。\n\n是否使用 AI 智能调解冲突？\n\n"
                                   "（选择否将手动解决冲突）").arg(remoteName, remoteBranch),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::Yes);
                if (reply == QMessageBox::Yes) {
                    ConflictResolveDialog dlg(m_currentRepoPath,
                                              QStringLiteral("%1/%2").arg(remoteName, remoteBranch),
                                              this);
                    dlg.exec();
                    onRefreshFileStatus();
                }
                return;
            }

            if (errorMsg.contains(QStringLiteral("would be overwritten by merge"), Qt::CaseInsensitive)
                || errorMsg.contains(QStringLiteral("Your local changes"), Qt::CaseInsensitive)) {
                QMessageBox::warning(this,
                                     QStringLiteral("本地有未提交的改动"),
                                     QStringLiteral("检测到本地有未提交的改动，拉取可能会覆盖这些改动。\n\n"
                                                    "建议：先提交或暂存（stash）本地改动后再执行 Pull。\n\n"
                                                    "错误详情：\n%1")
                                         .arg(errorMsg));
                refreshStatusBar(QStringLiteral("Pull 失败：本地有未提交改动"));
                return;
            }

            // 历史无关：两个仓库独立创建，没有共同祖先
            if (errorMsg.contains(QStringLiteral("unrelated histories"), Qt::CaseInsensitive)) {
                const QMessageBox::StandardButton reply = QMessageBox::question(
                    this,
                    QStringLiteral("历史无关"),
                    QStringLiteral("本地仓库和远程仓库的提交历史没有共同祖先。\n\n"
                                   "这通常是因为本地通过 git init 创建、远程独立创建导致的。\n"
                                   "是否允许合并不相关的历史？（--allow-unrelated-histories）\n\n"
                                   "选择是后将再次执行 Pull 并合并两边的历史。"),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No);
                if (reply != QMessageBox::Yes) {
                    refreshStatusBar(QStringLiteral("已取消 Pull"));
                    return;
                }
                // 带 --allow-unrelated-histories 重试
                refreshStatusBar(QStringLiteral("正在 Pull（合并无关历史）：%1/%2 ...")
                                     .arg(remoteName, remoteBranch));
                showBusyIndicator(QStringLiteral("正在从 %1/%2 拉取（合并无关历史）...")
                                      .arg(remoteName, remoteBranch));
                const GitService::Result retryResult = GitService::runGitCommand(
                    m_currentRepoPath,
                    QStringList{QStringLiteral("pull"),
                                QStringLiteral("--no-edit"),
                                QStringLiteral("--allow-unrelated-histories"),
                                remoteName,
                                remoteBranch},
                    120000);
                hideBusyIndicator();
                if (!retryResult.success) {
                    QString retryError = retryResult.standardError.trimmed();
                    if (retryError.isEmpty()) {
                        retryError = retryResult.standardOutput.trimmed();
                    }
                    // 本地有未提交改动，合并会覆盖
                    if (retryError.contains(QStringLiteral("would be overwritten"), Qt::CaseInsensitive)
                        || retryError.contains(QStringLiteral("Your local changes"), Qt::CaseInsensitive)) {
                        QMessageBox::warning(this,
                                             QStringLiteral("本地有未提交的改动"),
                                             QStringLiteral("以下文件有未提交的改动，Pull 会覆盖它们：\n\n%1\n\n"
                                                            "请先提交（commit）或暂存（stash）这些改动，然后再 Pull。")
                                                 .arg(retryError));
                        refreshStatusBar(QStringLiteral("Pull 失败：本地有未提交改动"));
                        return;
                    }
                    QMessageBox::warning(this,
                                         QStringLiteral("拉取失败"),
                                         QStringLiteral("合并无关历史后仍失败：\n%1")
                                             .arg(retryError));
                    refreshStatusBar(QStringLiteral("Pull 失败"));
                    return;
                }
                QMessageBox::information(this,
                                         QStringLiteral("拉取成功"),
                                         QStringLiteral("已成功合并无关历史。\n\n%1")
                                             .arg(retryResult.standardOutput.trimmed().isEmpty()
                                                      ? QStringLiteral("已更新到最新。")
                                                      : retryResult.standardOutput.trimmed()));
                refreshStatusBar(QStringLiteral("已 Pull：%1/%2").arg(remoteName, remoteBranch));
                onRefreshFileStatus();
                return;
            }

            QMessageBox::warning(this,
                                 QStringLiteral("拉取失败"),
                                 QStringLiteral("git pull 执行失败：\n%1").arg(errorMsg));
            refreshStatusBar(QStringLiteral("Pull 失败：%1/%2").arg(remoteName, remoteBranch));
            return;
        }

        QString outputMsg = result.standardOutput.trimmed();
        if (outputMsg.isEmpty()) {
            outputMsg = QStringLiteral("已更新到最新。");
        }

        QMessageBox::information(this,
                                 QStringLiteral("拉取成功"),
                                 QStringLiteral("已成功从「%1/%2」拉取更新。\n\n%3")
                                     .arg(remoteName, remoteBranch, outputMsg));
        refreshStatusBar(QStringLiteral("已 Pull：%1/%2").arg(remoteName, remoteBranch));
        onRefreshFileStatus();
    });
    connect(ui->actionAiSettings, &QAction::triggered, this, [this]() {
        AiSettingsDialog dialog(this);
        if (dialog.exec() == QDialog::Accepted) {
            saveAIConfig(dialog.apiUrl(), dialog.apiKey(),
                         dialog.modelName(), dialog.timeout());
            refreshStatusBar(QStringLiteral("AI 设置已保存"));
        }
    });
    connect(ui->actionPreferences, &QAction::triggered, this, [this]() {
        openBackgroundDialog();
    });
    connect(ui->actionHelpDocs, &QAction::triggered, this, [this]() {
        HelpDialog dialog(this);
        dialog.exec();
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this]() {
        const QString text = QStringLiteral(
            "<h3>SmartGit 智能客户端 v1.0.0</h3>"
            "<p>首届瑞通杯AI黑客松 参赛作品 — <b>五只能</b></p>"
            "<hr>"
            "<p><b>技术栈</b></p>"
            "<p>"
            "C++17 · Qt %1 (Widgets / Network) · Git CLI · LLM API<br>"
            "QMake / CMake · Qt Test · Inno Setup"
            "</p>"
            "<hr>"
            "<p>武汉大学 2025-2026  DevOps 课程项目</p>"
            "<p><small>Copyright &copy; 2026 五只能</small></p>"
        ).arg(QStringLiteral(QT_VERSION_STR));
        QMessageBox::about(this, QStringLiteral("关于 SmartGit"), text);
    });
    // ── AI 生成提交信息 ──
    connect(ui->buttonGenerateMessage, &QPushButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            refreshStatusBar(QStringLiteral("请先打开仓库"));
            return;
        }

        // 收集变更文件及其 diff（同时获取暂存区和工作区的变更）
        QStringList changedFiles;
        QStringList fileDiffs;
        for (const GitService::FileStatus &s : m_cachedStatus) {
            if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!'))
                continue;
            if (s.xStatus.isSpace() && s.yStatus.isSpace())
                continue;
            changedFiles << QStringLiteral("%1 (%2)").arg(s.path, describeStatus(s));

            // 工作区 diff（未暂存的修改）
            const QString workDiff = getFileDiff(m_currentRepoPath, s.path);
            // 暂存区 diff（已 git add 的修改）
            const GitService::Result stagedResult = GitService::getFileDiff(
                m_currentRepoPath, s.path, true);
            const QString stagedDiff = stagedResult.success
                ? stagedResult.standardOutput : QString();

            if (!workDiff.isEmpty() || !stagedDiff.isEmpty()) {
                QString combined;
                if (!workDiff.isEmpty())
                    combined += QStringLiteral("【工作区】\n") + workDiff;
                if (!stagedDiff.isEmpty()) {
                    if (!combined.isEmpty())
                        combined += QStringLiteral("\n\n");
                    combined += QStringLiteral("【暂存区】\n") + stagedDiff;
                }
                fileDiffs << QStringLiteral("=== %1 ===\n%2").arg(s.path, combined);
            }
        }

        if (changedFiles.isEmpty()) {
            refreshStatusBar(QStringLiteral("没有变更文件，无需生成提交信息"));
            return;
        }

        QString apiUrl = getAIApiUrl();
        QString apiKey = getAIApiKey();
        QString model  = getAIModel();

        if (apiUrl.isEmpty() || apiKey.isEmpty()) {
            QMessageBox::information(this,
                QStringLiteral("AI 未配置"),
                QStringLiteral("请先在 文件 → AI 设置 中填写 API 信息并保存。"));
            return;
        }

        QString prompt = QStringLiteral(
            "你是一个 Git 提交信息生成助手。\n"
            "根据以下文件变更内容，生成一条符合 Conventional Commits 规范的提交信息。\n"
            "格式: <type>(<scope>): <description>\n"
            "type 可选: feat, fix, docs, style, refactor, test, chore, perf\n"
            "用中文描述。\n"
            "只输出一行提交信息，不要多余的文字、不要解释、不要对话。\n\n"
            "变更文件：\n%1\n\n"
            "文件差异 / 内容：\n%2")
            .arg(changedFiles.join(QStringLiteral("\n")),
                 fileDiffs.join(QStringLiteral("\n\n")));

        // 截断过长的 prompt（DeepSeek 等 API 对总 token 有限制）
        if (prompt.size() > 12000) {
            prompt = prompt.left(12000) + QStringLiteral("\n\n...（因内容过长已截断）");
        }

        // ── 异步调用 AI（不阻塞 UI） ──
        auto *dlg = new QDialog(this);
        dlg->setWindowTitle(QStringLiteral("AI 生成中"));
        dlg->setFixedSize(320, 120);
        dlg->setWindowFlags((dlg->windowFlags() & ~Qt::WindowContextHelpButtonHint)
                            | Qt::Dialog | Qt::WindowTitleHint);
        dlg->setModal(true);
        auto *dlgLayout = new QVBoxLayout(dlg);
        dlgLayout->setSpacing(16);
        auto *dlgLabel = new QLabel(QStringLiteral("⏳ AI 正在生成提交信息…\n请稍候"), dlg);
        dlgLabel->setAlignment(Qt::AlignCenter);
        dlgLabel->setStyleSheet(QStringLiteral("font-size:14px; color:#4b5563; padding-top:16px;"));
        dlgLayout->addWidget(dlgLabel);
        auto *cancelBtn = new QPushButton(QStringLiteral("取消"), dlg);
        cancelBtn->setCursor(Qt::PointingHandCursor);
        cancelBtn->setStyleSheet(QStringLiteral(
            "QPushButton { padding:6px 20px; border-radius:4px; background:#f0f2f5; }"
            "QPushButton:hover { background:#e5e7eb; }"));
        dlgLayout->addWidget(cancelBtn, 0, Qt::AlignCenter);

        // 构建请求
        QJsonObject userMsg;
        userMsg[QStringLiteral("role")]    = QStringLiteral("user");
        userMsg[QStringLiteral("content")] = prompt;
        QJsonArray messages;
        messages.append(userMsg);
        QJsonObject body;
        body[QStringLiteral("model")]    = model;
        body[QStringLiteral("messages")] = messages;
        QByteArray requestData = QJsonDocument(body).toJson(QJsonDocument::Compact);

        auto *mgr = new QNetworkAccessManager(dlg);
        QNetworkRequest req{QUrl(apiUrl)};
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        req.setRawHeader("Authorization", QStringLiteral("Bearer %1").arg(apiKey).toUtf8());
        req.setTransferTimeout(getAITimeout() * 1000);
        QNetworkReply *reply = mgr->post(req, requestData);

        refreshStatusBar(QStringLiteral("AI 生成中…"));
        showBusyIndicator(QStringLiteral("AI 正在生成提交信息…"));

        // 请求完成 → 关闭对话框、处理结果
        connect(reply, &QNetworkReply::finished, this, [this, dlg, reply]() {
            hideBusyIndicator();
            dlg->close();

            // 用户取消 → 静默忽略
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                reply->deleteLater();
                return;
            }
            if (reply->error() != QNetworkReply::NoError) {
                // 读取响应正文（即使出错，服务端也可能返回详细错误信息）
                const QByteArray errBody = reply->readAll();
                QString detail = reply->errorString();
                if (!errBody.isEmpty()) {
                    // 尝试解析 JSON 错误信息
                    QJsonDocument errDoc = QJsonDocument::fromJson(errBody);
                    if (errDoc.isObject()) {
                        QJsonObject errObj = errDoc.object();
                        // DeepSeek/OpenAI 格式: { "error": { "message": "...", "type": "..." } }
                        if (errObj.contains(QStringLiteral("error"))) {
                            QJsonObject e = errObj[QStringLiteral("error")].toObject();
                            if (e.contains(QStringLiteral("message")))
                                detail = e[QStringLiteral("message")].toString();
                        }
                    }
                    if (detail.length() > 300)
                        detail = detail.left(300) + QStringLiteral("...");
                }
                QMessageBox::warning(this,
                    QStringLiteral("AI 调用失败"),
                    QStringLiteral("AI 调用失败。\n错误: %1\n\n请检查网络和 AI 设置。")
                        .arg(detail));
                refreshStatusBar(QStringLiteral("AI 生成失败"));
                reply->deleteLater();
                return;
            }

            const QByteArray data = reply->readAll();
            reply->deleteLater();

            QJsonDocument doc = QJsonDocument::fromJson(data);
            if (doc.isNull() || !doc.isObject()) {
                QMessageBox::warning(this, QStringLiteral("解析失败"),
                    QStringLiteral("AI 返回了无法解析的响应。"));
                refreshStatusBar(QStringLiteral("AI 响应解析失败"));
                return;
            }

            const QString result = doc.object()[QStringLiteral("choices")]
                .toArray()[0].toObject()[QStringLiteral("message")]
                .toObject()[QStringLiteral("content")].toString().trimmed();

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

        // 取消按钮 → 中止请求并关闭
        connect(cancelBtn, &QPushButton::clicked, dlg, [dlg, reply]() {
            reply->abort();
            dlg->close();
        });

        // 弹窗关闭时清理（若请求尚未完成则中止）
        connect(dlg, &QDialog::finished, this, [this, reply](int) {
            if (!reply->isFinished()) {
                reply->abort();
            }
            refreshStatusBar(QStringLiteral("已取消 AI 生成"));
        });

        dlg->exec();
    });

    connect(ui->buttonOpenRepoWelcome, &QPushButton::clicked, this, &MainWindow::openRepositoryPrototype);
    connect(ui->buttonInitRepoWelcome, &QPushButton::clicked, this, &MainWindow::initRepository);
    connect(ui->buttonCloneRepoWelcome, &QPushButton::clicked, this, &MainWindow::cloneRepositoryPrototype);
    connect(ui->buttonCommit, &QPushButton::clicked, this, &MainWindow::onCommit);

    setupHeaderBar();

    if (m_refreshButton != nullptr) {
        connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::onRefreshFileStatus);
    }
    if (ui->editFileSearch != nullptr) {
        connect(ui->editFileSearch, &QLineEdit::textChanged, this, [this]() { refreshFileTree(); });
    }
    if (ui->checkChangedOnly != nullptr) {
        connect(ui->checkChangedOnly, &QCheckBox::toggled, this, [this]() { refreshFileTree(); });
    }
    if (ui->treeFiles != nullptr) {
        connect(ui->treeFiles, &QTreeWidget::itemClicked, this, &MainWindow::onTreeItemClicked);
        connect(ui->treeFiles, &QTreeWidget::customContextMenuRequested,
                this, &MainWindow::onTreeItemContextMenuRequested);
    }
    // ── merge2.0: diff preview close + history refresh ──
    if (ui->buttonClosePreview != nullptr) {
        connect(ui->buttonClosePreview, &QPushButton::clicked, this, &MainWindow::onCloseDiffView);
    }
    if (ui->buttonRefreshHistory != nullptr) {
        connect(ui->buttonRefreshHistory, &QPushButton::clicked,
                this, &MainWindow::onRefreshHistory);
    }
    // ── frontend: commit detail on double click ──
    if (ui->treeHistory != nullptr) {
        connect(ui->treeHistory, &QTreeWidget::itemDoubleClicked,
                this, &MainWindow::onCommitDoubleClicked);
    }

    // 事件驱动的焦点监听：当应用焦点回到本窗口时，触发一次刷新。
    // 不使用任何轮询（不设置 QTimer 的重复触发）。
    if (m_debounceTimer != nullptr) {
        connect(m_debounceTimer, &QTimer::timeout, this, &MainWindow::onRefreshFileStatus);
    }
    QGuiApplication *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (app != nullptr) {
        connect(app, &QGuiApplication::focusWindowChanged,
                this, &MainWindow::onApplicationFocusChanged);
    }
}

void MainWindow::setupStatusBar()
{
    m_repoLabel = new QLabel(QStringLiteral("仓库：-"), this);
    m_statsLabel = new QLabel(QStringLiteral("↑0 ↓0"), this);
    m_operationLabel = new QLabel(QStringLiteral("状态：-"), this);

    statusBar()->addWidget(m_repoLabel, 1);
    statusBar()->addPermanentWidget(m_statsLabel);
    statusBar()->addPermanentWidget(m_operationLabel);
}

bool MainWindow::isChangedOnlyFilter() const
{
    return ui->checkChangedOnly != nullptr && ui->checkChangedOnly->isChecked();
}

QString MainWindow::searchKeyword() const
{
    if (ui->editFileSearch == nullptr) {
        return QString();
    }
    return ui->editFileSearch->text().trimmed();
}

QString MainWindow::describeStatus(const GitService::FileStatus &status) const
{
    const QChar x = status.xStatus;
    const QChar y = status.yStatus;

    // 无变更的已跟踪文件
    if (x.isSpace() && y.isSpace()) {
        return QStringLiteral("无变更");
    }

    const QChar X = x.toUpper();
    const QChar Y = y.toUpper();

    // 特殊状态优先给出明确文案，便于用户一眼识别。
    if (X == QLatin1Char('!') && Y == QLatin1Char('!')) {
        return QStringLiteral("已忽略");
    }
    if (X == QLatin1Char('?') && Y == QLatin1Char('?')) {
        return QStringLiteral("未跟踪");
    }
    if (X == QLatin1Char('U') || Y == QLatin1Char('U')
        || (X == QLatin1Char('A') && Y == QLatin1Char('A'))
        || (X == QLatin1Char('D') && Y == QLatin1Char('D'))) {
        return QStringLiteral("冲突");
    }

    // 将 git 状态码翻译为中文变更类型。
    auto typeText = [](QChar code) -> QString {
        switch (code.toUpper().toLatin1()) {
        case 'M': return QStringLiteral("修改");
        case 'A': return QStringLiteral("新增");
        case 'D': return QStringLiteral("删除");
        case 'R': return QStringLiteral("重命名");
        case 'C': return QStringLiteral("复制");
        case 'T': return QStringLiteral("类型变更");
        default:  return QString();
        }
    };

    // X 表示暂存区（已暂存）变更，Y 表示工作树（未暂存）变更。
    const bool staged = !x.isSpace() && X != QLatin1Char('?');
    const bool unstaged = !y.isSpace();

    // 主变更类型：优先展示工作树改动，其次暂存区改动。
    QString type = typeText(!y.isSpace() ? y : x);
    if (type.isEmpty()) {
        type = QStringLiteral("变更");
    }

    if (staged && unstaged) {
        return QStringLiteral("%1 · 部分暂存").arg(type);
    }
    if (staged) {
        return QStringLiteral("%1 · 已暂存").arg(type);
    }
    return type;
}

QString MainWindow::summarizeAggregatedStatus(const QVector<GitService::FileStatus> &statuses) const
{
    int modified = 0;
    int untracked = 0;
    int added = 0;
    int deleted = 0;
    int renamed = 0;
    int conflict = 0;
    int unmodified = 0;

    for (const GitService::FileStatus &s : statuses) {
        const QChar x = s.xStatus.toUpper();
        const QChar y = s.yStatus.toUpper();
        // 无变更的已跟踪文件
        if (s.xStatus.isSpace() && s.yStatus.isSpace()) {
            ++unmodified;
            continue;
        }
        if (x == QLatin1Char('?') && y == QLatin1Char('?')) {
            ++untracked;
            continue;
        }
        if (x == QLatin1Char('!') && y == QLatin1Char('!')) {
            continue;
        }
        if (x == QLatin1Char('U') || y == QLatin1Char('U')
            || (x == QLatin1Char('A') && y == QLatin1Char('A'))
            || (x == QLatin1Char('D') && y == QLatin1Char('D'))) {
            ++conflict;
            continue;
        }
        if (x == QLatin1Char('R') || y == QLatin1Char('R')) {
            ++renamed;
            continue;
        }
        if (x == QLatin1Char('A') || y == QLatin1Char('A')) {
            ++added;
        }
        if (x == QLatin1Char('D') || y == QLatin1Char('D')) {
            ++deleted;
        }
        if (x == QLatin1Char('M') || y == QLatin1Char('M')) {
            ++modified;
        }
    }

    QStringList parts;
    if (modified > 0) {
        parts.append(QStringLiteral("修改 %1").arg(modified));
    }
    if (added > 0) {
        parts.append(QStringLiteral("新增 %1").arg(added));
    }
    if (deleted > 0) {
        parts.append(QStringLiteral("删除 %1").arg(deleted));
    }
    if (renamed > 0) {
        parts.append(QStringLiteral("重命名 %1").arg(renamed));
    }
    if (untracked > 0) {
        parts.append(QStringLiteral("未跟踪 %1").arg(untracked));
    }
    if (conflict > 0) {
        parts.append(QStringLiteral("冲突 %1").arg(conflict));
    }
    if (parts.isEmpty()) {
        return QStringLiteral("无变更");
    }
    return parts.join(QStringLiteral("，"));
}

void MainWindow::refreshFileTree()
{
    if (ui->treeFiles == nullptr) {
        return;
    }

    ui->treeFiles->blockSignals(true);
    ui->treeFiles->clear();
    ui->treeFiles->blockSignals(false);

    const QString repo = m_currentRepoPath;
    if (repo.isEmpty()) {
        auto *empty = new QTreeWidgetItem(QStringList{QStringLiteral("（尚未打开仓库）"), QString()});
        empty->setFlags(empty->flags() & ~Qt::ItemIsSelectable);
        empty->setData(PathColumn, FullPathRole, QString());
        ui->treeFiles->addTopLevelItem(empty);
        ui->labelUncommittedCount->setText(QStringLiteral("0 个文件未提交"));
        return;
    }

    const QString keyword = searchKeyword();
    const bool changedOnly = isChangedOnlyFilter();

    auto isIgnored = [](const GitService::FileStatus &s) {
        return s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!');
    };
    auto isUnmodified = [](const GitService::FileStatus &s) {
        return s.xStatus.isSpace() && s.yStatus.isSpace();
    };

    // 按文件类型分类（Qt Creator 风格）
    QVector<GitService::FileStatus> headerFiles;
    QVector<GitService::FileStatus> sourceFiles;
    QVector<GitService::FileStatus> uiFiles;
    QVector<GitService::FileStatus> otherFiles;
    QVector<GitService::FileStatus> rootFiles;
    int totalChanged = 0;

    for (const GitService::FileStatus &status : m_cachedStatus) {
        if (isIgnored(status)) {
            continue;
        }
        if (!isUnmodified(status)) {
            ++totalChanged;
        }
        // 搜索过滤
        if (!keyword.isEmpty() && !status.path.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        // 只看变更文件过滤
        if (changedOnly && isUnmodified(status)) {
            continue;
        }
        // 按扩展名分类
        const QString lower = status.path.toLower();
        if (lower.endsWith(QStringLiteral(".h")) || lower.endsWith(QStringLiteral(".hpp"))
            || lower.endsWith(QStringLiteral(".hxx"))) {
            headerFiles.append(status);
        } else if (lower.endsWith(QStringLiteral(".cpp"))
                   || lower.endsWith(QStringLiteral(".cc"))
                   || lower.endsWith(QStringLiteral(".cxx"))
                   || lower.endsWith(QStringLiteral(".c"))) {
            sourceFiles.append(status);
        } else if (lower.endsWith(QStringLiteral(".ui"))) {
            uiFiles.append(status);
        } else if (!status.path.contains(QLatin1Char('/'))) {
            rootFiles.append(status);
        } else {
            otherFiles.append(status);
        }
    }

    // 获取当前分支名，用于根节点标题
    const QString branch = GitService::getCurrentBranch(repo);
    const QString repoName = QFileInfo(repo).fileName();
    const QString rootTitle = branch.isEmpty()
                                  ? repoName
                                  : QStringLiteral("%1 [%2]").arg(repoName, branch);

    // 创建根节点（仓库名 + 分支），加粗以突出层级。
    auto *rootItem = new QTreeWidgetItem(QStringList{rootTitle, QString()});
    rootItem->setData(PathColumn, FullPathRole, repo);
    rootItem->setData(PathColumn, KindRole, QStringLiteral("root"));
    rootItem->setExpanded(true);
    {
        QFont f = rootItem->font(PathColumn);
        f.setBold(true);
        rootItem->setFont(PathColumn, f);
        rootItem->setForeground(PathColumn, QBrush(QColor(0x11, 0x18, 0x27)));
    }
    ui->treeFiles->addTopLevelItem(rootItem);

    // 辅助 lambda：为单个文件子项设置图标、文件名前景色与状态列样式，
    // 使文字配色与磨砂卡片风格的圆点图标保持一致。
    auto decorateFileItem = [this](QTreeWidgetItem *fileItem,
                                    const GitService::FileStatus &status) {
        fileItem->setData(PathColumn, FullPathRole, status.path);
        fileItem->setData(PathColumn, KindRole, QStringLiteral("file"));
        // 彩色圆点图标
        fileItem->setIcon(PathColumn, makeGitStatusIcon(status));

        const QChar x = status.xStatus.toUpper();
        const QChar y = status.yStatus.toUpper();

        // 文件名前景色：与 makeGitStatusIcon 的描边色系一致，色调偏柔和。
        QColor nameColor(0x1f, 0x2a, 0x37);
        if (x == QLatin1Char('U') || y == QLatin1Char('U')
            || (x == QLatin1Char('A') && y == QLatin1Char('A'))
            || (x == QLatin1Char('D') && y == QLatin1Char('D'))) {
            nameColor = QColor(0xcb, 0x55, 0x21); // 冲突：橙红
        } else if (x == QLatin1Char('?') && y == QLatin1Char('?')) {
            nameColor = QColor(0x2d, 0x6a, 0x1e); // 未跟踪：绿
        } else if (x == QLatin1Char('M') || y == QLatin1Char('M')) {
            nameColor = QColor(0x8a, 0x66, 0x00); // 修改：琥珀
        } else if (x == QLatin1Char('A') || y == QLatin1Char('A')) {
            nameColor = QColor(0x1a, 0x7a, 0x7a); // 新增：青
        } else if (x == QLatin1Char('D') || y == QLatin1Char('D')) {
            nameColor = QColor(0x88, 0x88, 0x88); // 删除：灰
        } else if (x == QLatin1Char('R') || y == QLatin1Char('R')) {
            nameColor = QColor(0x8a, 0x5c, 0xaa); // 重命名：紫
        }
        fileItem->setForeground(PathColumn, QBrush(nameColor));

        // 状态列：中文描述，右对齐、灰色小字，作为次要信息弱化呈现。
        fileItem->setText(StatusColumn, describeStatus(status));
        fileItem->setForeground(StatusColumn, QBrush(QColor(0x8a, 0x92, 0xa0)));
        fileItem->setTextAlignment(StatusColumn, Qt::AlignRight | Qt::AlignVCenter);
        fileItem->setToolTip(PathColumn, status.path);
    };

    // 辅助 lambda：创建分类节点并添加文件子项
    auto createCategoryNode = [&](QTreeWidgetItem *parent,
                                   const QString &title,
                                   const QVector<GitService::FileStatus> &files) {
        if (files.isEmpty()) {
            return;
        }
        // 分类节点标题附带文件数量，便于快速概览。
        auto *catItem = new QTreeWidgetItem(
            parent, QStringList{QStringLiteral("%1 (%2)").arg(title).arg(files.size()), QString()});
        catItem->setData(PathColumn, KindRole, QStringLiteral("category"));
        catItem->setExpanded(true);
        {
            QFont f = catItem->font(PathColumn);
            f.setBold(true);
            catItem->setFont(PathColumn, f);
            catItem->setForeground(PathColumn, QBrush(QColor(0x4b, 0x55, 0x63)));
        }
        for (const GitService::FileStatus &status : files) {
            const QString fileName = QFileInfo(status.path).fileName();
            auto *fileItem = new QTreeWidgetItem(catItem, QStringList{fileName, QString()});
            decorateFileItem(fileItem, status);
        }
    };

    // 根目录下的其他文件（如 .pro）
    if (!rootFiles.isEmpty()) {
        for (const GitService::FileStatus &status : rootFiles) {
            const QString fileName = QFileInfo(status.path).fileName();
            auto *fileItem = new QTreeWidgetItem(rootItem, QStringList{fileName, QString()});
            decorateFileItem(fileItem, status);
        }
    }

    // 按 Qt Creator 顺序：头文件 → 源文件 → 界面文件 → 其他
    createCategoryNode(rootItem, QStringLiteral("头文件"), headerFiles);
    createCategoryNode(rootItem, QStringLiteral("源文件"), sourceFiles);
    createCategoryNode(rootItem, QStringLiteral("界面文件"), uiFiles);
    if (!otherFiles.isEmpty()) {
        createCategoryNode(rootItem, QStringLiteral("其他文件"), otherFiles);
    }

    // 如果所有分类都为空（空仓库或过滤后无结果）
    bool hasAny = !rootFiles.isEmpty() || !headerFiles.isEmpty()
                  || !sourceFiles.isEmpty() || !uiFiles.isEmpty() || !otherFiles.isEmpty();
    if (!hasAny) {
        auto *hint = new QTreeWidgetItem(rootItem,
                                          QStringList{QStringLiteral("（当前没有文件）"), QString()});
        hint->setFlags(hint->flags() & ~Qt::ItemIsSelectable);
    }

    ui->labelUncommittedCount->setText(QStringLiteral("%1 个文件未提交").arg(totalChanged));
}


void MainWindow::refreshStatusBar(const QString &operationState)
{
    if (!operationState.isNull()) {
        m_operationState = operationState;
    }

    if (m_currentRepoPath.isEmpty()) {
        m_repoLabel->setText(QStringLiteral("仓库：未打开仓库"));
    } else {
        const QString branch = GitService::getCurrentBranch(m_currentRepoPath);
        const QString upstream = GitService::getCurrentUpstream(m_currentRepoPath);
        if (branch.isEmpty()) {
            m_repoLabel->setText(QStringLiteral("仓库：%1").arg(m_currentRepoPath));
        } else if (upstream.isEmpty()) {
            m_repoLabel->setText(QStringLiteral("仓库：%1  |  分支：%2  |  远端：无")
                                     .arg(m_currentRepoPath, branch));
        } else {
            m_repoLabel->setText(QStringLiteral("仓库：%1  |  分支：%2  |  远端：%3")
                                     .arg(m_currentRepoPath, branch, upstream));
        }
    }

    int changed = 0;
    int untracked = 0;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!')) {
            continue;
        }
        // 无变更的已跟踪文件不参与统计
        if (s.xStatus.isSpace() && s.yStatus.isSpace()) {
            continue;
        }
        if (s.xStatus == QLatin1Char('?') && s.yStatus == QLatin1Char('?')) {
            ++untracked;
        } else {
            ++changed;
        }
    }
    m_statsLabel->setText(QStringLiteral("↑%1 ↓%2").arg(changed).arg(untracked));

    // ── frontend: 冲突检测 ──
    int conflicts = 0;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        const QChar x = s.xStatus.toUpper();
        const QChar y = s.yStatus.toUpper();
        if (x == QLatin1Char('U') || y == QLatin1Char('U')
            || (x == QLatin1Char('A') && y == QLatin1Char('A'))
            || (x == QLatin1Char('D') && y == QLatin1Char('D'))) {
            ++conflicts;
        }
    }

    if (conflicts > 0) {
        // 冲突警示色随系统主题调整明度，保持可读性。
        const bool isDark = palette().color(QPalette::Window).lightness() < 128;
        const QString warnColor = isDark ? QStringLiteral("#ff9a6b") : QStringLiteral("#cb5521");
        m_operationLabel->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(warnColor));
        m_operationLabel->setText(QStringLiteral("⚠ 冲突文件：%1 个 — %2").arg(conflicts).arg(m_operationState));
    } else {
        m_operationLabel->setStyleSheet(QString());
        m_operationLabel->setText(QStringLiteral("状态：%1").arg(m_operationState));
    }
}

void MainWindow::openRepositoryPrototype()
{
    const QString repoPath = QFileDialog::getExistingDirectory(this,
                                                               QStringLiteral("选择本地仓库目录"),
                                                               QString());
    if (repoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消打开仓库"));
        return;
    }

    const QFileInfo gitDir(QStringLiteral("%1/.git").arg(repoPath));
    if (!gitDir.exists()) {
        QMessageBox::warning(this,
                             QStringLiteral("无法打开仓库"),
                             QStringLiteral("%1 不是有效的 Git 仓库（未找到 .git）。").arg(repoPath));
        refreshStatusBar(QStringLiteral("打开失败：%1 不是 Git 仓库").arg(repoPath));
        return;
    }

    m_currentRepoPath = repoPath;
    onRefreshFileStatus();
    loadCommitHistory();
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(true);
    saveRecentRepo(repoPath);
    refreshStatusBar(QStringLiteral("已打开仓库"));
}

void MainWindow::initRepository()
{
    if (!GitService::isGitAvailable()) {
        GitSetupDialog dlg(GitSetupDialog::Warning, this);
        dlg.exec(); // 用户可在安装后点"重新检测"，或点"跳过"继续
        if (!dlg.isGitReady()) {
            // 用户选择跳过，不再执行操作
            refreshStatusBar(QStringLiteral("初始化失败：未检测到 Git"));
            return;
        }
    }

    const QString directory = QFileDialog::getExistingDirectory(this,
                                                                QStringLiteral("选择目录作为 Git 仓库"),
                                                                QString());
    if (directory.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消初始化仓库"));
        return;
    }

    GitService service;
    const GitService::Result result = service.initRepository(directory);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("初始化仓库失败"),
                             result.toString());
        refreshStatusBar(QStringLiteral("初始化仓库失败：%1").arg(directory));
        return;
    }

    m_currentRepoPath = directory;
    onRefreshFileStatus();
    loadCommitHistory();
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(true);
    saveRecentRepo(directory);
    refreshStatusBar(QStringLiteral("已在 %1 初始化 Git 仓库").arg(directory));
}

void MainWindow::cloneRepositoryPrototype()
{
    CloneDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("已取消克隆仓库"));
        return;
    }

    const QString repoPath = dialog.localPath().trimmed();
    if (repoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("克隆成功，但本地目录为空，未进入仓库"));
        return;
    }

    m_currentRepoPath = repoPath;
    onRefreshFileStatus();
    loadCommitHistory();
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(true);
    saveRecentRepo(repoPath);
    refreshStatusBar(QStringLiteral("克隆完成：%1").arg(repoPath));
}

void MainWindow::onRefreshFileStatus()
{
    m_cachedStatus.clear();
    if (m_currentRepoPath.isEmpty()) {
        refreshFileTree();
        refreshStatusBar(QStringLiteral("未打开仓库"));
        return;
    }

    if (!GitService::isGitAvailable()) {
        refreshStatusBar(QStringLiteral("⚠ Git 不可用"));
        refreshFileTree();
        return;
    }

    // 冲突/合并进行中时，绝不能自动 git add .：那会把带冲突标记的文件暂存、
    // 清除其未合并（UU）状态，导致用户永远看不到、也无法手动解决冲突。
    // 仅在没有合并进行、且没有冲突文件时，才沿用既有的"自动暂存全部变更"行为。
    const bool mergeInProgress = GitService::isMergeInProgress(m_currentRepoPath);
    const bool hasConflicts = mergeInProgress || GitService::hasConflicts(m_currentRepoPath);
    if (!hasConflicts) {
        // 先把工作区所有变更（新增/修改/删除）纳入暂存区，再读取最新状态。
        // 这样文件状态中能准确反映当前仓库中所有"已暂存"或"未跟踪"的文件。
        const GitService::Result addResult = GitService::addAll(m_currentRepoPath);
        if (!addResult.success) {
            refreshStatusBar(QStringLiteral("git add . 失败：%1").arg(addResult.standardError));
        }
    }

    QString errorHint;
    // 读取有变更的文件状态（git status --porcelain）
    const GitService::Result result = GitService::readFileStatus(m_currentRepoPath,
                                                                  &m_cachedStatus,
                                                                  &errorHint);
    if (!result.success) {
        QString message = errorHint.isEmpty() ? result.toString() : errorHint;
        refreshStatusBar(QStringLiteral("刷新失败：%1").arg(message));
        refreshFileTree();
        return;
    }

    // 读取所有已跟踪文件（git ls-files），合并无变更的已跟踪文件
    QVector<GitService::FileStatus> trackedFiles;
    const GitService::Result trackedResult = GitService::listTrackedFiles(m_currentRepoPath,
                                                                            &trackedFiles);
    if (trackedResult.success) {
        // 用 QSet 快速查找已存在于 m_cachedStatus 中的路径
        QSet<QString> existingPaths;
        existingPaths.reserve(m_cachedStatus.size());
        for (const GitService::FileStatus &s : m_cachedStatus) {
            existingPaths.insert(s.path);
        }
        // 将无变更的已跟踪文件追加到 m_cachedStatus
        m_cachedStatus.reserve(m_cachedStatus.size() + trackedFiles.size());
        for (const GitService::FileStatus &tf : trackedFiles) {
            if (!existingPaths.contains(tf.path)) {
                m_cachedStatus.append(tf);
            }
        }
    }

    refreshStatusBar(QStringLiteral("已刷新文件状态：%1").arg(summarizeAggregatedStatus(m_cachedStatus)));

    refreshFileTree();
    refreshHistoryView();
    refreshGraphView();
    updateHeaderInfo();
}

void MainWindow::onCommit()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("无法提交"),
                             QStringLiteral("当前未打开仓库，无法执行提交。"));
        refreshStatusBar(QStringLiteral("提交失败：未打开仓库"));
        return;
    }

    const QString message = ui->editCommitMessage->text().trimmed();
    if (message.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("提交信息为空"),
                             QStringLiteral("请填写提交说明后再提交。"));
        refreshStatusBar(QStringLiteral("提交失败：提交信息为空"));
        return;
    }

    const GitService::Result result = GitService::commit(m_currentRepoPath, message);
    if (!result.success) {
        QMessageBox::warning(this,
                             QStringLiteral("提交失败"),
                             QStringLiteral("git commit 执行失败：\n%1").arg(result.standardError));
        refreshStatusBar(QStringLiteral("提交失败：%1").arg(result.standardError));
        return;
    }

    ui->editCommitMessage->clear();
    onRefreshFileStatus();
    QMessageBox::information(this,
                             QStringLiteral("提交成功"),
                             QStringLiteral("已成功提交：\n%1").arg(message));
    refreshStatusBar(QStringLiteral("提交成功：%1").arg(message));
}

void MainWindow::onApplicationFocusChanged(QWindow *focusWindow)
{
    // 不使用任何轮询：只有当应用焦点再次回到本窗口时才触发一次刷新。
    if (focusWindow == nullptr) {
        return;
    }
    // 只在焦点属于本主窗口时才刷新：避免弹窗/其他子窗口来回切换时反复刷新。
    if (focusWindow != windowHandle()) {
        return;
    }
    if (m_currentRepoPath.isEmpty()) {
        return;
    }
    if (m_debounceTimer != nullptr) {
        // 防抖：在小时间窗内的多次焦点变化只触发一次刷新。
        m_debounceTimer->start();
    } else {
        onRefreshFileStatus();
    }
}

void MainWindow::onTreeItemClicked(QTreeWidgetItem *item)
{
    if (item == nullptr) {
        return;
    }
    const QString kind = item->data(PathColumn, KindRole).toString();
    const QString path = item->data(PathColumn, FullPathRole).toString();
    if (kind == QStringLiteral("file")) {
        refreshStatusBar(QStringLiteral("选中文件：%1  (%2)").arg(path, item->text(StatusColumn)));
        showFileDiff(path);
    } else if (kind == QStringLiteral("dir")) {
        refreshStatusBar(QStringLiteral("展开/折叠目录：%1").arg(path));
    }
}

void MainWindow::onTreeItemContextMenuRequested(const QPoint &pos)
{
    if (ui->treeFiles == nullptr) {
        return;
    }
    QTreeWidgetItem *item = ui->treeFiles->itemAt(pos);
    if (item == nullptr) {
        return;
    }

    const QString kind = item->data(PathColumn, KindRole).toString();
    if (kind != QStringLiteral("file")) {
        return;
    }

    const QString path = item->data(PathColumn, FullPathRole).toString();
    if (path.isEmpty()) {
        return;
    }

    // Determine file status
    QChar xStatus = QLatin1Char(' ');
    QChar yStatus = QLatin1Char(' ');
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.path == path) {
            xStatus = s.xStatus;
            yStatus = s.yStatus;
            break;
        }
    }

    QMenu menu(this);

    // Stage: file has working-tree changes that aren't staged yet
    const bool hasWorkTreeChanges = (yStatus != QLatin1Char(' ') && yStatus != QLatin1Char('?'));
    // Unstage: file has staged changes
    const bool hasStagedChanges = (xStatus != QLatin1Char(' ') && xStatus != QLatin1Char('?'));
    // Discardable: file has any changes in working tree
    const bool canDiscard = hasWorkTreeChanges || (xStatus == QLatin1Char('?') && yStatus == QLatin1Char('?'));

    // Check if this file is in conflict
    const bool isConflict = (xStatus == QLatin1Char('U') || yStatus == QLatin1Char('U')
                             || (xStatus == QLatin1Char('A') && yStatus == QLatin1Char('A'))
                             || (xStatus == QLatin1Char('D') && yStatus == QLatin1Char('D')));

    QAction *actionStage = nullptr;
    QAction *actionUnstage = nullptr;
    QAction *actionDiscard = nullptr;
    QAction *actionResolve = nullptr;
    QAction *actionUseOurs = nullptr;
    QAction *actionUseTheirs = nullptr;
    QAction *actionEditFile = nullptr;
    QAction *actionAbortMerge = nullptr;

    if (isConflict) {
        menu.addAction(QStringLiteral("── 冲突解决 ──"))->setEnabled(false);
        actionUseOurs = menu.addAction(QStringLiteral("使用我们的版本 (ours)"));
        actionUseTheirs = menu.addAction(QStringLiteral("使用他们的版本 (theirs)"));
        actionEditFile = menu.addAction(QStringLiteral("在编辑器中打开手动编辑…"));
        actionResolve = menu.addAction(QStringLiteral("标记为已解决 (git add)"));
        menu.addSeparator();
        actionAbortMerge = menu.addAction(QStringLiteral("中止合并 (放弃所有冲突)"));
    } else {
        if (hasWorkTreeChanges) {
            actionStage = menu.addAction(QStringLiteral("暂存此文件"));
        }
        if (hasStagedChanges) {
            actionUnstage = menu.addAction(QStringLiteral("取消暂存"));
        }
        if (canDiscard) {
            actionDiscard = menu.addAction(QStringLiteral("丢弃修改"));
        }
    }

    menu.addSeparator();
    QAction *actionInfo = menu.addAction(QStringLiteral("查看文件状态"));
    QAction *actionSemanticDiff = menu.addAction(QStringLiteral("🔮 AI 语义分析"));

    if (menu.actions().isEmpty()) {
        return;
    }

    const QPoint globalPos = ui->treeFiles->viewport()->mapToGlobal(pos);
    QAction *chosen = menu.exec(globalPos);

    if (chosen == nullptr) {
        return;
    }

    if (chosen == actionStage) {
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("add"), QStringLiteral("--"), path});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已暂存：%1").arg(path));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("暂存失败"),
                                 QStringLiteral("git add 执行失败：\n%1").arg(r.standardError));
        }
    } else if (chosen == actionUnstage) {
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("reset"), QStringLiteral("HEAD"), QStringLiteral("--"), path});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已取消暂存：%1").arg(path));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("取消暂存失败"),
                                 QStringLiteral("git reset 执行失败：\n%1").arg(r.standardError));
        }
    } else if (chosen == actionResolve) {
        // git add to mark as resolved
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("add"), QStringLiteral("--"), path});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已标记为已解决：%1").arg(path));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("操作失败"),
                                 r.standardError);
        }
    } else if (chosen == actionUseOurs) {
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("checkout"), QStringLiteral("--ours"), QStringLiteral("--"), path});
        if (r.success) {
            // git add to mark resolved
            GitService::runGitCommand(m_currentRepoPath,
                                       QStringList{QStringLiteral("add"), QStringLiteral("--"), path});
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已使用我们的版本：%1").arg(path));
        } else {
            QMessageBox::warning(this, QStringLiteral("操作失败"), r.standardError);
        }
    } else if (chosen == actionUseTheirs) {
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("checkout"), QStringLiteral("--theirs"), QStringLiteral("--"), path});
        if (r.success) {
            GitService::runGitCommand(m_currentRepoPath,
                                       QStringList{QStringLiteral("add"), QStringLiteral("--"), path});
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已使用他们的版本：%1").arg(path));
        } else {
            QMessageBox::warning(this, QStringLiteral("操作失败"), r.standardError);
        }
    } else if (chosen == actionEditFile) {
        // 用系统默认编辑器打开冲突文件，供用户手动删除标记并保留想要的内容。
        const QString fullPath = m_currentRepoPath + QLatin1Char('/') + path;
        const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(fullPath));
        if (opened) {
            refreshStatusBar(QStringLiteral("已在外部编辑器打开：%1（编辑保存后请右键『标记为已解决』）").arg(path));
        } else {
            QMessageBox::warning(this, QStringLiteral("无法打开"),
                QStringLiteral("无法用系统默认程序打开该文件：\n%1").arg(fullPath));
        }
    } else if (chosen == actionAbortMerge) {
        const QMessageBox::StandardButton confirm = QMessageBox::question(
            this,
            QStringLiteral("确认中止合并"),
            QStringLiteral("将执行 git merge --abort，放弃本次合并并回到合并前状态。\n"
                           "所有冲突处理都会丢失，确定继续吗？"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (confirm != QMessageBox::Yes) {
            return;
        }
        const GitService::Result r = GitService::abortMerge(m_currentRepoPath);
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已中止合并，仓库已回到合并前状态。"));
        } else {
            QMessageBox::warning(this, QStringLiteral("中止合并失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    } else if (chosen == actionDiscard) {
        const QMessageBox::StandardButton confirm = QMessageBox::question(
            this,
            QStringLiteral("确认丢弃"),
            QStringLiteral("确定要丢弃「%1」的所有未提交修改吗？此操作不可撤销。").arg(path),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (confirm != QMessageBox::Yes) {
            return;
        }
        const GitService::Result r = GitService::runGitCommand(
            m_currentRepoPath,
            QStringList{QStringLiteral("checkout"), QStringLiteral("--"), path});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已丢弃修改：%1").arg(path));
        } else {
            // Try git restore for newer git versions
            const GitService::Result r2 = GitService::runGitCommand(
                m_currentRepoPath,
                QStringList{QStringLiteral("restore"), QStringLiteral("--"), path});
            if (r2.success) {
                onRefreshFileStatus();
                refreshStatusBar(QStringLiteral("已丢弃修改：%1").arg(path));
            } else {
                QMessageBox::warning(this,
                                     QStringLiteral("丢弃失败"),
                                     QStringLiteral("git checkout/restore 执行失败：\n%1").arg(r.standardError));
            }
        }
    } else if (chosen == actionInfo) {
        QMessageBox::information(this,
                                 QStringLiteral("文件状态"),
                                 QStringLiteral("%1\n状态：%2").arg(path, item->text(StatusColumn)));
    } else if (chosen == actionSemanticDiff) {
        const bool isClean = xStatus.isSpace() && yStatus.isSpace();
        if (isClean) {
            QMessageBox::information(this, QStringLiteral("无变更"),
                                     QStringLiteral("该文件没有变更。\n\n"
                                                    "语义 Diff 分析的是代码变更的意图和影响，"
                                                    "对无变更的文件没有意义。"));
            return;
        }
        QString diffContent;
        GitService::Result diffResult = GitService::getFileDiff(m_currentRepoPath, path, false);
        if (diffResult.success && !diffResult.standardOutput.isEmpty()) {
            diffContent = diffResult.standardOutput;
        } else {
            diffResult = GitService::getFileDiff(m_currentRepoPath, path, true);
            if (diffResult.success && !diffResult.standardOutput.isEmpty()) {
                diffContent = diffResult.standardOutput;
            }
        }
        if (diffContent.trimmed().isEmpty()) {
            QMessageBox::information(this, QStringLiteral("无 Diff"),
                                     QStringLiteral("无法获取该文件的 diff。\n\n"
                                                    "语义 Diff 分析的是 git diff 内容，\n"
                                                    "对于无 diff 的文件（如未跟踪新文件）没有意义。\n"
                                                    "请对已修改的文件使用此功能。"));
            return;
        }
        SemanticDiffDialog dlg(path, diffContent, m_currentRepoPath, this);
        dlg.exec();
        refreshStatusBar(QStringLiteral("AI 语义 Diff 完成：%1").arg(path));
    }
}

// ═══════════════════════════════════════════════════════════════
//  merge2.0: Diff preview (HTML formatted)
// ═══════════════════════════════════════════════════════════════

void MainWindow::onCloseDiffView()
{
    // 差异预览区常时显示，关闭时清空内容并给出占位提示。
    if (ui->labelPreviewFileName != nullptr) {
        ui->labelPreviewFileName->clear();
    }
    if (ui->textDiffView != nullptr) {
        const QString hintColor = palette().color(QPalette::PlaceholderText).name();
        ui->textDiffView->setHtml(
            QStringLiteral("<div style='color:%1;padding:40px;text-align:center;"
                           "font-size:13px;'>选择左侧文件查看差异</div>").arg(hintColor));
    }
}

void MainWindow::showFileDiff(const QString &filePath)
{
    if (m_currentRepoPath.isEmpty()) {
        return;
    }
    if (ui->textDiffView == nullptr || ui->labelPreviewFileName == nullptr) {
        return;
    }

    // 在差异预览区显示（常时显示，无需切换页）
    ui->labelPreviewFileName->setText(filePath);

    // ── frontend: 检查是否为未跟踪文件，是则直接显示内容 ──
    bool isUntracked = false;
    bool isConflicted = false;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.path != filePath) {
            continue;
        }
        if (s.xStatus == QLatin1Char('?') && s.yStatus == QLatin1Char('?')) {
            isUntracked = true;
        }
        const QChar x = s.xStatus.toUpper();
        const QChar y = s.yStatus.toUpper();
        if (x == QLatin1Char('U') || y == QLatin1Char('U')
            || (x == QLatin1Char('A') && y == QLatin1Char('A'))
            || (x == QLatin1Char('D') && y == QLatin1Char('D'))) {
            isConflicted = true;
        }
        break;
    }

    // 冲突文件：显示工作区内容，并高亮 <<<<<<< / ======= / >>>>>>> 三段标记，
    // 便于用户直观看到"我们的"与"他们的"两个版本并手动选择。
    if (isConflicted) {
        const QString content = GitService::getConflictContent(m_currentRepoPath, filePath);
        ui->labelPreviewFileName->setText(filePath + QStringLiteral("  (冲突 — 请解决)"));
        ui->textDiffView->setHtml(formatConflictAsHtml(content));
        return;
    }

    if (isUntracked) {
        const QString fullPath = m_currentRepoPath + QLatin1Char('/') + filePath;
        QFile file(fullPath);
        if (file.open(QFile::ReadOnly | QFile::Text)) {
            QString content = file.readAll();
            file.close();
            if (content.length() > 50000) {
                content = content.left(50000) + QStringLiteral("\n\n... （文件过长，仅显示前 50000 字符）");
            }
            ui->textDiffView->setPlainText(content);
            return;
        }
    }

    // ── merge2.0: 严格遵循 git diff 行为 ──
    // 1. 先获取工作区 diff（git diff -- <file>）：工作区 vs 暂存区
    // 2. 若工作区无变更且暂存区有变更，获取暂存区 diff（git diff --cached -- <file>）
    // 3. 都没有变更则显示空提示
    GitService::Result result = GitService::getFileDiff(m_currentRepoPath, filePath, false);

    QString diffText;
    bool isStaged = false;
    if (result.success && !result.standardOutput.isEmpty()) {
        diffText = result.standardOutput;
    } else {
        result = GitService::getFileDiff(m_currentRepoPath, filePath, true);
        if (result.success && !result.standardOutput.isEmpty()) {
            diffText = result.standardOutput;
            isStaged = true;
        }
    }

    if (diffText.isEmpty()) {
        // 严格遵循 git diff：无变更时不显示原文，只给出空提示（提示色跟随系统占位色）
        const QString hintColor = palette().color(QPalette::PlaceholderText).name();
        ui->textDiffView->setHtml(
            QStringLiteral("<div style='color:%1;padding:40px;text-align:center;font-size:13px;'>该文件无变更</div>")
                .arg(hintColor));
        return;
    }

    // 暂存区变更时在标题上标注
    if (isStaged) {
        ui->labelPreviewFileName->setText(filePath + QStringLiteral("  (已暂存)"));
    }

    // 格式化 diff 为带颜色的 HTML
    ui->textDiffView->setHtml(formatDiffAsHtml(diffText));
}

QString MainWindow::formatDiffAsHtml(const QString &diffText) const
{
    // 依据系统调色板自适应明暗，颜色随系统主题变化。
    const QPalette pal = palette();
    const QColor base = pal.color(QPalette::Base);
    const QColor text = pal.color(QPalette::Text);
    const bool isDark = base.lightness() < 128;

    // 语义色（新增/删除）随明暗主题调整明度，保持可读对比度。
    const QString addFg   = isDark ? QStringLiteral("#7ee787") : QStringLiteral("#116329");
    const QString addBg   = isDark ? QStringLiteral("#1b3320") : QStringLiteral("#e6ffed");
    const QString delFg   = isDark ? QStringLiteral("#ff9a9a") : QStringLiteral("#b31d28");
    const QString delBg   = isDark ? QStringLiteral("#3a1d1f") : QStringLiteral("#ffeef0");
    const QString hunkFg  = isDark ? QStringLiteral("#d2a8ff") : QStringLiteral("#6f42c1");
    const QString metaFg  = pal.color(QPalette::PlaceholderText).name();
    const QString metaBg  = pal.color(QPalette::AlternateBase).name();
    const QString plainFg = text.name();
    const QString plainBg = base.name();

    QStringList lines = diffText.split(QLatin1Char('\n'));
    QString html;
    html += QStringLiteral(
        "<pre style='margin:0;font-family:Consolas,Courier New,monospace;font-size:13px;line-height:1.6;'>");

    for (const QString &line : lines) {
        QString escaped = line.toHtmlEscaped();
        QString colorStyle;

        if (line.startsWith(QLatin1String("diff --git"))) {
            colorStyle = QStringLiteral("color:%1;background:%2;font-weight:600;").arg(metaFg, metaBg);
        } else if (line.startsWith(QLatin1String("index "))
                   || line.startsWith(QLatin1String("--- "))
                   || line.startsWith(QLatin1String("+++ "))) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(metaFg, metaBg);
        } else if (line.startsWith(QLatin1String("@@"))) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(hunkFg, metaBg);
        } else if (line.startsWith(QLatin1Char('+')) && !line.startsWith(QLatin1String("+++"))) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(addFg, addBg);
        } else if (line.startsWith(QLatin1Char('-')) && !line.startsWith(QLatin1String("---"))) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(delFg, delBg);
        } else {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(plainFg, plainBg);
        }

        html += QStringLiteral("<span style='%1'>%2</span>\n").arg(colorStyle, escaped);
    }

    html += QStringLiteral("</pre>");
    return html;
}

QString MainWindow::formatConflictAsHtml(const QString &content) const
{
    // 依据系统调色板自适应明暗。
    const QPalette pal = palette();
    const QColor base = pal.color(QPalette::Base);
    const QColor text = pal.color(QPalette::Text);
    const bool isDark = base.lightness() < 128;

    // "我们的"版本用绿色系，"他们的"版本用蓝色系，标记行用高亮背景。
    const QString oursFg   = isDark ? QStringLiteral("#7ee787") : QStringLiteral("#116329");
    const QString oursBg   = isDark ? QStringLiteral("#16281c") : QStringLiteral("#e6ffed");
    const QString theirsFg = isDark ? QStringLiteral("#79c0ff") : QStringLiteral("#0a3069");
    const QString theirsBg = isDark ? QStringLiteral("#0d2136") : QStringLiteral("#e7f0ff");
    const QString markFg   = isDark ? QStringLiteral("#ffa657") : QStringLiteral("#953800");
    const QString markBg   = pal.color(QPalette::AlternateBase).name();
    const QString plainFg  = text.name();
    const QString plainBg  = base.name();

    QString html;
    html += QStringLiteral(
        "<pre style='margin:0;font-family:Consolas,Courier New,monospace;font-size:13px;line-height:1.6;'>");

    // region: 0=正常, 1=我们的(ours), 2=他们的(theirs)
    int region = 0;
    const QStringList lines = content.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString escaped = line.toHtmlEscaped();
        QString colorStyle;

        if (line.startsWith(QLatin1String("<<<<<<<"))) {
            region = 1;
            colorStyle = QStringLiteral("color:%1;background:%2;font-weight:600;").arg(markFg, markBg);
        } else if (line.startsWith(QLatin1String("|||||||"))) {
            // diff3 风格的共同祖先分隔，视为标记行。
            colorStyle = QStringLiteral("color:%1;background:%2;font-weight:600;").arg(markFg, markBg);
        } else if (line.startsWith(QLatin1String("======="))) {
            region = 2;
            colorStyle = QStringLiteral("color:%1;background:%2;font-weight:600;").arg(markFg, markBg);
        } else if (line.startsWith(QLatin1String(">>>>>>>"))) {
            region = 0;
            colorStyle = QStringLiteral("color:%1;background:%2;font-weight:600;").arg(markFg, markBg);
        } else if (region == 1) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(oursFg, oursBg);
        } else if (region == 2) {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(theirsFg, theirsBg);
        } else {
            colorStyle = QStringLiteral("color:%1;background:%2;").arg(plainFg, plainBg);
        }

        html += QStringLiteral("<span style='%1'>%2</span>\n").arg(colorStyle, escaped);
    }

    html += QStringLiteral("</pre>");
    return html;
}

void MainWindow::loadCommitHistory()
{
    if (m_currentRepoPath.isEmpty() || ui->treeHistory == nullptr) {
        return;
    }

    ui->treeHistory->clear();

    QVector<GitService::CommitInfo> commits;
    QString errorHint;
    GitService::Result result = GitService::getCommitLog(
        m_currentRepoPath, &commits, 100, &errorHint, /*allBranches=*/true);

    if (!result.success) {
        QTreeWidgetItem *item = new QTreeWidgetItem(
            ui->treeHistory,
            QStringList{QStringLiteral("加载提交历史失败")});
        item->setForeground(0, QBrush(palette().color(QPalette::PlaceholderText)));
        return;
    }

    if (commits.isEmpty()) {
        QTreeWidgetItem *item = new QTreeWidgetItem(
            ui->treeHistory,
            QStringList{QStringLiteral("暂无提交记录")});
        item->setForeground(0, QBrush(palette().color(QPalette::PlaceholderText)));
        return;
    }

    // 计算 VSCode 风格泳道布局。
    int maxColumns = 1;
    const QVector<RowGraph> graph =
        CommitGraphDelegate::buildGraph(commits, &maxColumns);
    if (m_commitGraphDelegate != nullptr) {
        m_commitGraphDelegate->setMaxColumns(maxColumns);
    }

    for (int i = 0; i < commits.size(); ++i) {
        const GitService::CommitInfo &commit = commits[i];
        QTreeWidgetItem *item = new QTreeWidgetItem(ui->treeHistory);
        if (i < graph.size()) {
            item->setData(0, CommitRole::Graph, QVariant::fromValue(graph[i]));
        }
        item->setData(0, CommitRole::Hash, commit.hash);
        item->setData(0, CommitRole::ShortHash, commit.shortHash);
        item->setData(0, CommitRole::Subject, commit.message);
        item->setData(0, CommitRole::Author, commit.author);
        item->setData(0, CommitRole::RelDate, commit.relativeDate);
        item->setData(0, CommitRole::Refs, commit.refs);
        // 保留旧角色，供既有双击逻辑与其它代码取 hash。
        item->setData(0, Qt::UserRole, commit.hash);
        item->setToolTip(0, QStringLiteral("%1  ·  %2  ·  %3\n\n%4")
                                .arg(commit.shortHash, commit.author,
                                     commit.date, commit.fullMessage));
    }

    if (ui->treeHistory->columnCount() > 0) {
        ui->treeHistory->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    }
}

void MainWindow::onRefreshHistory()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    loadCommitHistory();
}

void MainWindow::onHistoryContextMenu(const QPoint &pos)
{
    if (ui->treeHistory == nullptr || m_currentRepoPath.isEmpty()) {
        return;
    }
    QTreeWidgetItem *item = ui->treeHistory->itemAt(pos);
    if (item == nullptr) {
        return;
    }
    const QString hash = item->data(0, CommitRole::Hash).toString();
    const QString shortHash = item->data(0, CommitRole::ShortHash).toString();
    if (hash.isEmpty()) {
        return;
    }

    QMenu menu(this);
    QAction *actDetail = menu.addAction(QStringLiteral("查看提交详情"));
    menu.addSeparator();
    QAction *actCopyHash = menu.addAction(QStringLiteral("复制完整 Hash"));
    QAction *actCopyShort = menu.addAction(QStringLiteral("复制短 Hash"));
    menu.addSeparator();
    QAction *actResetSoft = menu.addAction(QStringLiteral("回退到此版本（保留工作区改动）"));
    QAction *actResetHard = menu.addAction(QStringLiteral("回退到此版本（丢弃后续所有改动）"));

    QAction *chosen = menu.exec(ui->treeHistory->viewport()->mapToGlobal(pos));
    if (chosen == actDetail) {
        onCommitDoubleClicked(item);
    } else if (chosen == actCopyHash) {
        QApplication::clipboard()->setText(hash);
        refreshStatusBar(QStringLiteral("已复制 Hash：%1").arg(hash));
    } else if (chosen == actCopyShort) {
        QApplication::clipboard()->setText(shortHash);
        refreshStatusBar(QStringLiteral("已复制短 Hash：%1").arg(shortHash));
    } else if (chosen == actResetSoft) {
        const QMessageBox::StandardButton c = QMessageBox::question(this,
            QStringLiteral("确认回退"),
            QStringLiteral("将执行 git reset --soft %1\nHEAD 将移到该版本，工作区改动保留。继续吗？").arg(shortHash),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (c != QMessageBox::Yes) return;
        // ── 保存回退前的 HEAD，用于后续恢复 ──
        const GitService::Result headRet = GitService::runGitCommand(
            m_currentRepoPath, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        const QString preHash = headRet.success ? headRet.standardOutput.trimmed() : QString();
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            {QStringLiteral("reset"), QStringLiteral("--soft"), hash});
        if (r.success) {
            m_preUndoHeadHash = preHash;
            loadCommitHistory();
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已回退到 %1（改动已保留）").arg(shortHash));
        } else {
            QMessageBox::warning(this, QStringLiteral("回退失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    } else if (chosen == actResetHard) {
        const QMessageBox::StandardButton c = QMessageBox::warning(this,
            QStringLiteral("确认回退（危险操作）"),
            QStringLiteral("将执行 git reset --hard %1\n\n"
                           "此操作将丢弃 %1 之后的所有提交和所有工作区改动。\n"
                           "可在撤销菜单中「恢复上次撤销」找回，确定继续吗？").arg(shortHash),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (c != QMessageBox::Yes) return;
        // ── 保存回退前的 HEAD，用于后续恢复 ──
        const GitService::Result headRet = GitService::runGitCommand(
            m_currentRepoPath, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        const QString preHash = headRet.success ? headRet.standardOutput.trimmed() : QString();
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            {QStringLiteral("reset"), QStringLiteral("--hard"), hash});
        if (r.success) {
            m_preUndoHeadHash = preHash;
            loadCommitHistory();
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已回退到 %1（后续提交已丢弃）").arg(shortHash));
        } else {
            QMessageBox::warning(this, QStringLiteral("回退失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    }
}

// ═══════════════════════════════════════════════════════════════
//  frontend: Commit detail / Stash / Recent repos / Busy indicator
// ═══════════════════════════════════════════════════════════════

void MainWindow::onCommitDoubleClicked(QTreeWidgetItem *item)
{
    if (item == nullptr || m_currentRepoPath.isEmpty()) {
        return;
    }
    // 从条目数据角色读取完整 hash（图谱委托填充）。
    QString hash = item->data(0, CommitRole::Hash).toString();
    if (hash.isEmpty()) {
        hash = item->data(0, Qt::UserRole).toString();
    }
    if (hash.isEmpty()) {
        return;
    }

    // Run git show
    const GitService::Result result = GitService::runGitCommand(
        m_currentRepoPath,
        QStringList{QStringLiteral("show"), QStringLiteral("--no-color"), hash});

    if (ui->textDiffView != nullptr) {
        if (ui->labelPreviewFileName != nullptr) {
            ui->labelPreviewFileName->setText(QStringLiteral("提交 %1").arg(hash));
        }
        if (result.success && !result.standardOutput.isEmpty()) {
            ui->textDiffView->setPlainText(result.standardOutput);
        } else {
            ui->textDiffView->setPlainText(
                QStringLiteral("（无法获取提交详情：%1）")
                    .arg(result.standardError.isEmpty()
                             ? QStringLiteral("未知错误") : result.standardError));
        }
    }
    refreshStatusBar(QStringLiteral("查看提交：%1").arg(hash));
}

void MainWindow::onStashAction()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }

    // Build a small dialog for stash operations
    QDialog stashDialog(this);
    stashDialog.setWindowTitle(QStringLiteral("Stash 管理"));
    stashDialog.resize(480, 340);

    auto *layout = new QVBoxLayout(&stashDialog);

    // Stash list
    auto *stashList = new QListWidget(&stashDialog);
    layout->addWidget(new QLabel(QStringLiteral("Stash 列表："), &stashDialog));
    layout->addWidget(stashList);

    // Refresh stash list
    auto refreshStashList = [&]() {
        stashList->clear();
        QStringList stashes;
        const GitService::Result r = GitService::stashList(m_currentRepoPath, &stashes);
        if (r.success && !stashes.isEmpty()) {
            for (const QString &s : stashes) {
                stashList->addItem(s.trimmed());
            }
        } else {
            stashList->addItem(QStringLiteral("（暂无 stash）"));
        }
    };
    refreshStashList();

    // Buttons
    auto *btnLayout = new QHBoxLayout();
    auto *pushBtn = new QPushButton(QStringLiteral("暂存修改"), &stashDialog);
    auto *popBtn = new QPushButton(QStringLiteral("弹出最近"), &stashDialog);
    auto *closeBtn = new QPushButton(QStringLiteral("关闭"), &stashDialog);
    btnLayout->addStretch();
    btnLayout->addWidget(pushBtn);
    btnLayout->addWidget(popBtn);
    btnLayout->addWidget(closeBtn);
    layout->addLayout(btnLayout);

    connect(pushBtn, &QPushButton::clicked, [&]() {
        bool ok = false;
        const QString msg = QInputDialog::getText(
            &stashDialog,
            QStringLiteral("Stash Push"),
            QStringLiteral("Stash 说明（可选）："),
            QLineEdit::Normal, QString(), &ok);
        if (!ok) return; // cancelled

        const GitService::Result r = GitService::stashPush(m_currentRepoPath, msg);
        if (r.success) {
            refreshStashList();
            onRefreshFileStatus();
            QMessageBox::information(&stashDialog,
                                     QStringLiteral("Stash 成功"),
                                     QStringLiteral("当前修改已暂存到 stash。"));
        } else {
            QMessageBox::warning(&stashDialog,
                                 QStringLiteral("Stash 失败"),
                                 QStringLiteral("git stash push 执行失败：\n%1")
                                     .arg(r.standardError));
        }
    });

    connect(popBtn, &QPushButton::clicked, [&]() {
        const QMessageBox::StandardButton confirm = QMessageBox::question(
            &stashDialog,
            QStringLiteral("确认弹出"),
            QStringLiteral("确定要弹出最近一次 stash 吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (confirm != QMessageBox::Yes) return;

        const GitService::Result r = GitService::stashPop(m_currentRepoPath);
        if (r.success) {
            refreshStashList();
            onRefreshFileStatus();
            QMessageBox::information(&stashDialog,
                                     QStringLiteral("Stash Pop 成功"),
                                     QStringLiteral("已恢复最近一次 stash。"));
        } else {
            QMessageBox::warning(&stashDialog,
                                 QStringLiteral("Stash Pop 失败"),
                                 QStringLiteral("git stash pop 执行失败：\n%1")
                                     .arg(r.standardError));
        }
    });

    connect(closeBtn, &QPushButton::clicked, &stashDialog, &QDialog::accept);

    stashDialog.exec();
}

void MainWindow::saveRecentRepo(const QString &path)
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    QStringList repos = settings.value(QStringLiteral("recentRepos")).toStringList();
    repos.removeAll(path);       // avoid duplicates
    repos.prepend(path);         // most recent first
    while (repos.size() > 5) {
        repos.removeLast();
    }
    settings.setValue(QStringLiteral("recentRepos"), repos);
    settings.sync();
    loadRecentRepos();
}

void MainWindow::loadRecentRepos()
{
    if (m_recentRepoList == nullptr) {
        return;
    }
    m_recentRepoList->clear();

    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    const QStringList repos = settings.value(QStringLiteral("recentRepos")).toStringList();

    if (repos.isEmpty()) {
        auto *hint = new QListWidgetItem(QStringLiteral("（暂无最近仓库）"));
        hint->setFlags(hint->flags() & ~Qt::ItemIsSelectable);
        hint->setForeground(QBrush(palette().color(QPalette::PlaceholderText)));
        m_recentRepoList->addItem(hint);
        return;
    }

    for (const QString &repo : repos) {
        const QFileInfo gitDir(QStringLiteral("%1/.git").arg(repo));
        const QString label = gitDir.exists()
                                  ? QStringLiteral("%1  [%2]").arg(repo, QStringLiteral("可用"))
                                  : QStringLiteral("%1  [不存在]").arg(repo);
        auto *item = new QListWidgetItem(label);
        item->setData(Qt::UserRole, repo);
        if (!gitDir.exists()) {
            item->setForeground(QBrush(palette().color(QPalette::PlaceholderText)));
        }
        m_recentRepoList->addItem(item);
    }
}

void MainWindow::showBusyIndicator(const QString &message)
{
    if (m_progressBar != nullptr) {
        m_progressBar->setVisible(true);
    }
    m_operationLabel->setText(message);
    QApplication::processEvents();
}

void MainWindow::hideBusyIndicator()
{
    if (m_progressBar != nullptr) {
        m_progressBar->setVisible(false);
    }
}

// ═══════════════════════════════════════════════════════════════
//  frontend: UI enhancements (LightButton, DecoBg, Welcome, Toolbar)
// ═══════════════════════════════════════════════════════════════

void MainWindow::setupLightIndicator()
{
    // Welcome page light
    m_welcomeLight = new LightButton(this);
    m_welcomeLight->setFixedSize(14, 14);
    m_welcomeLight->setGreen();
    statusBar()->addPermanentWidget(m_welcomeLight);

    // Workspace light
    m_lightIndicator = new LightButton(this);
    m_lightIndicator->setFixedSize(14, 14);
    m_lightIndicator->setGreen();
    statusBar()->addPermanentWidget(m_lightIndicator);
}

void MainWindow::setupDecoBackground()
{
    m_decoBg = new DecoBg(this);
    m_decoBg->attachTo(ui->pageWelcome);

    // 工作区页面也需要装饰背景
    auto *workspaceDeco = new DecoBg(this);
    workspaceDeco->attachTo(ui->pageWorkspace);

    // 磨砂玻璃卡片的柔和投影，营造"悬浮"层次（QSS 无 box-shadow，用图形特效）。
    const auto addSoftShadow = [](QWidget *card, int blur, int dy, int alpha) {
        if (card == nullptr) return;
        auto *shadow = new QGraphicsDropShadowEffect(card);
        shadow->setBlurRadius(blur);
        shadow->setOffset(0, dy);
        shadow->setColor(QColor(60, 90, 150, alpha));
        card->setGraphicsEffect(shadow);
    };
    addSoftShadow(ui->frameWelcomeCard, 48, 12, 70);
    addSoftShadow(ui->frameCommitBar, 28, 6, 45);
}

void MainWindow::setupWelcomeContent()
{
    ui->labelWelcomeTitle->setText(QStringLiteral("Git 智能客户端"));
    ui->labelWelcomeHint->setText(QStringLiteral("打开本地仓库、初始化新仓库或克隆远程仓库开始体验。"));
    ui->labelWelcomeMenuHint->setText(QStringLiteral("Have a nice commit."));

    // ── Recent repositories list ──
    m_recentRepoList = new QListWidget(this);
    m_recentRepoList->setMaximumHeight(150);
    m_recentRepoList->setToolTip(QStringLiteral("最近打开的仓库，点击可直接打开"));
    // Insert into the welcome card layout, before the menu hint label
    QVBoxLayout *cardLayout = qobject_cast<QVBoxLayout *>(ui->frameWelcomeCard->layout());
    if (cardLayout != nullptr) {
        // Insert before the last item (labelWelcomeMenuHint)
        const int insertPos = cardLayout->count() - 1;
        cardLayout->insertWidget(insertPos, m_recentRepoList);
    }

    // ── Git 状态指示 ──
    auto *gitStatusLayout = new QHBoxLayout();
    gitStatusLayout->setSpacing(6);
    auto *gitDot = new QLabel(this);
    gitDot->setFixedSize(8, 8);
    auto *gitLabel = new QLabel(this);
    QFont gitFont = gitLabel->font();
    gitFont.setPointSize(9);
    gitLabel->setFont(gitFont);

    const bool gitOk = GitService::isGitAvailable();
    if (gitOk) {
        QPixmap greenDot(8, 8);
        greenDot.fill(Qt::transparent);
        QPainter gp(&greenDot);
        gp.setRenderHint(QPainter::Antialiasing);
        gp.setBrush(QColor(0x22, 0xc5, 0x5e));
        gp.setPen(Qt::NoPen);
        gp.drawEllipse(QPointF(4, 4), 3.5, 3.5);
        gp.end();
        gitDot->setPixmap(greenDot);
        gitLabel->setText(QStringLiteral("Git 已就绪"));
        gitLabel->setStyleSheet(QStringLiteral("color:#22c55e;"));
    } else {
        QPixmap redDot(8, 8);
        redDot.fill(Qt::transparent);
        QPainter rp(&redDot);
        rp.setRenderHint(QPainter::Antialiasing);
        rp.setBrush(QColor(0xef, 0x44, 0x44));
        rp.setPen(Qt::NoPen);
        rp.drawEllipse(QPointF(4, 4), 3.5, 3.5);
        rp.end();
        gitDot->setPixmap(redDot);
        gitLabel->setText(QStringLiteral("Git 未安装"));
        gitLabel->setStyleSheet(QStringLiteral("color:#ef4444;"));
    }
    gitStatusLayout->addWidget(gitDot);
    gitStatusLayout->addWidget(gitLabel);
    gitStatusLayout->addStretch(1);

    if (cardLayout != nullptr) {
        const int insertPos = cardLayout->count() - 1;
        cardLayout->insertLayout(insertPos, gitStatusLayout);
    }

    connect(m_recentRepoList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        const QString path = item->data(Qt::UserRole).toString();
        if (!path.isEmpty()) {
            const QFileInfo gitDir(QStringLiteral("%1/.git").arg(path));
            if (!gitDir.exists()) {
                QMessageBox::warning(this,
                                     QStringLiteral("仓库不存在"),
                                     QStringLiteral("%1 中的 .git 目录已不存在，可能是被移动或删除了。").arg(path));
                loadRecentRepos(); // refresh list
                return;
            }
            m_currentRepoPath = path;
            onRefreshFileStatus();
            loadCommitHistory();
            ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
            ui->frameCommitBar->setVisible(true);
            refreshStatusBar(QStringLiteral("已打开仓库"));
        }
    });

    loadRecentRepos();
}

QIcon MainWindow::makeToolbarIcon(const QString &name, const QColor &color) const
{
    // 在 24x24 逻辑画布上绘制线描图标，支持高分屏。
    const int S = 24;
    const qreal dpr = this->devicePixelRatioF();
    QPixmap pm(int(S * dpr), int(S * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color);
    pen.setWidthF(2.0);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    if (name == QStringLiteral("commit")) {
        // 提交：对勾放进圆里
        p.drawEllipse(QPointF(12, 12), 8.5, 8.5);
        QPainterPath path;
        path.moveTo(8, 12.2);
        path.lineTo(11, 15);
        path.lineTo(16, 9.2);
        p.drawPath(path);
    } else if (name == QStringLiteral("pull")) {
        // 拉取：向下的箭头落到底线
        p.drawLine(QPointF(12, 4), QPointF(12, 15));
        QPainterPath a;
        a.moveTo(7.5, 10.5);
        a.lineTo(12, 15.5);
        a.lineTo(16.5, 10.5);
        p.drawPath(a);
        p.drawLine(QPointF(6, 19), QPointF(18, 19));
    } else if (name == QStringLiteral("push")) {
        // 推送：向上的箭头从底线出发
        p.drawLine(QPointF(12, 9), QPointF(12, 20));
        QPainterPath a;
        a.moveTo(7.5, 13.5);
        a.lineTo(12, 8.5);
        a.lineTo(16.5, 13.5);
        p.drawPath(a);
        p.drawLine(QPointF(6, 5), QPointF(18, 5));
    } else if (name == QStringLiteral("fetch")) {
        // 抓取：循环刷新的两段弧 + 箭头
        p.drawArc(QRectF(5, 5, 14, 14), 40 * 16, 260 * 16);
        QPainterPath a;
        a.moveTo(16.5, 4.5);
        a.lineTo(18.5, 7.2);
        a.lineTo(15.3, 8);
        p.drawPath(a);
    } else if (name == QStringLiteral("pr")) {
        // 拉取请求：两条竖线 + 分支圆点 + 汇合箭头
        p.drawEllipse(QPointF(7, 6), 2.2, 2.2);
        p.drawEllipse(QPointF(7, 18), 2.2, 2.2);
        p.drawEllipse(QPointF(17, 6), 2.2, 2.2);
        p.drawLine(QPointF(7, 8.2), QPointF(7, 15.8));
        QPainterPath c;
        c.moveTo(17, 8.2);
        c.cubicTo(17, 13, 12, 12, 9.2, 15.5);
        p.drawPath(c);
    } else if (name == QStringLiteral("branch")) {
        // 分支：主干竖线 + 分叉出的圆点
        p.drawEllipse(QPointF(7, 5), 2.2, 2.2);
        p.drawEllipse(QPointF(7, 19), 2.2, 2.2);
        p.drawEllipse(QPointF(17, 9), 2.2, 2.2);
        p.drawLine(QPointF(7, 7.2), QPointF(7, 16.8));
        QPainterPath c;
        c.moveTo(7, 12);
        c.cubicTo(13, 12, 17, 12, 17, 11.2);
        p.drawPath(c);
    } else if (name == QStringLiteral("merge")) {
        // 合并：两条支线汇入主干圆点
        p.drawEllipse(QPointF(7, 5), 2.2, 2.2);
        p.drawEllipse(QPointF(7, 19), 2.2, 2.2);
        p.drawEllipse(QPointF(17, 12), 2.2, 2.2);
        p.drawLine(QPointF(7, 7.2), QPointF(7, 16.8));
        QPainterPath c;
        c.moveTo(7, 9);
        c.cubicTo(7, 12, 12, 12, 14.8, 12);
        p.drawPath(c);
    } else if (name == QStringLiteral("stash")) {
        // 贮藏：托盘/收纳盒
        p.drawRoundedRect(QRectF(4.5, 6, 15, 12), 2, 2);
        p.drawLine(QPointF(4.5, 13), QPointF(9, 13));
        p.drawLine(QPointF(15, 13), QPointF(19.5, 13));
        p.drawLine(QPointF(9, 13), QPointF(10, 15));
        p.drawLine(QPointF(15, 13), QPointF(14, 15));
        p.drawLine(QPointF(10, 15), QPointF(14, 15));
    } else if (name == QStringLiteral("undo")) {
        // 撤销：逆时针回转箭头
        p.drawArc(QRectF(5, 6, 14, 13), -20 * 16, 250 * 16);
        QPainterPath a;
        a.moveTo(5.5, 5.5);
        a.lineTo(6, 9.5);
        a.lineTo(9.8, 8.2);
        p.drawPath(a);
    } else if (name == QStringLiteral("ai")) {
        // AI 审查：四角星火花 + 小星
        QPainterPath s;
        s.moveTo(10, 4);
        s.cubicTo(10.6, 8.4, 11.6, 9.4, 16, 10);
        s.cubicTo(11.6, 10.6, 10.6, 11.6, 10, 16);
        s.cubicTo(9.4, 11.6, 8.4, 10.6, 4, 10);
        s.cubicTo(8.4, 9.4, 9.4, 8.4, 10, 4);
        p.drawPath(s);
        p.drawLine(QPointF(16.5, 14.5), QPointF(18, 20));
        p.drawLine(QPointF(14.5, 17), QPointF(20, 18.5));
    } else if (name == QStringLiteral("tags")) {
        // 标签：吊牌 + 穿孔
        QPainterPath t;
        t.moveTo(11.5, 4.5);
        t.lineTo(19.5, 12.5);
        t.lineTo(12.5, 19.5);
        t.lineTo(4.5, 11.5);
        t.lineTo(4.5, 4.5);
        t.closeSubpath();
        p.drawPath(t);
        p.setBrush(color);
        p.drawEllipse(QPointF(8, 8), 1.3, 1.3);
        p.setBrush(Qt::NoBrush);
    } else if (name == QStringLiteral("remote")) {
        // 远端：云
        QPainterPath c;
        c.moveTo(7, 16);
        c.cubicTo(3.5, 16, 3.5, 11, 7.5, 11);
        c.cubicTo(8, 7, 14, 6.5, 15, 10.5);
        c.cubicTo(19, 10, 20, 15.5, 16.5, 16);
        c.closeSubpath();
        p.drawPath(c);
    } else if (name == QStringLiteral("submodule")) {
        // 子模块：大方块内嵌小方块
        p.drawRoundedRect(QRectF(4.5, 4.5, 11, 11), 2, 2);
        p.drawRoundedRect(QRectF(12, 12, 7.5, 7.5), 1.5, 1.5);
    } else if (name == QStringLiteral("ai-chat")) {
        // AI 对话：圆角对话气泡 + 三个点 + 右下小尾巴
        QPainterPath b;
        b.addRoundedRect(QRectF(4, 4.5, 16, 12), 3.5, 3.5);
        p.drawPath(b);
        p.drawLine(QPointF(8.5, 15.5), QPointF(7, 19.5));
        p.drawLine(QPointF(7, 19.5), QPointF(12, 16.3));
        p.setBrush(color);
        p.drawEllipse(QPointF(8.5, 10.5), 1.05, 1.05);
        p.drawEllipse(QPointF(12, 10.5), 1.05, 1.05);
        p.drawEllipse(QPointF(15.5, 10.5), 1.05, 1.05);
        p.setBrush(Qt::NoBrush);
    } else if (name == QStringLiteral("ai-conflict")) {
        // AI 调解：左右两条支线汇入中点 + 上方火花点缀
        p.drawEllipse(QPointF(5, 17), 2.0, 2.0);
        p.drawEllipse(QPointF(19, 17), 2.0, 2.0);
        QPainterPath l;
        l.moveTo(5, 15);
        l.cubicTo(5, 12, 9, 12, 12, 12);
        p.drawPath(l);
        QPainterPath r;
        r.moveTo(19, 15);
        r.cubicTo(19, 12, 15, 12, 12, 12);
        p.drawPath(r);
        // 顶部 AI 火花
        QPainterPath s;
        s.moveTo(12, 3);
        s.cubicTo(12.4, 6.2, 12.9, 6.7, 16, 7.1);
        s.cubicTo(12.9, 7.5, 12.4, 8, 12, 11.2);
        s.cubicTo(11.6, 8, 11.1, 7.5, 8, 7.1);
        s.cubicTo(11.1, 6.7, 11.6, 6.2, 12, 3);
        p.drawPath(s);
    } else if (name == QStringLiteral("ai-semantic")) {
        // AI 语义：代码尖括号 </> + 右上小火花
        QPainterPath lb;
        lb.moveTo(9, 7.5);
        lb.lineTo(4.5, 12);
        lb.lineTo(9, 16.5);
        p.drawPath(lb);
        QPainterPath rb;
        rb.moveTo(15, 7.5);
        rb.lineTo(19.5, 12);
        rb.lineTo(15, 16.5);
        p.drawPath(rb);
        p.drawLine(QPointF(13, 6.5), QPointF(11, 17.5));
        p.setBrush(color);
        p.drawEllipse(QPointF(18.5, 5.5), 1.15, 1.15);
        p.setBrush(Qt::NoBrush);
    }

    p.end();
    return QIcon(pm);
}

void MainWindow::setupCustomToolbar()
{
    // 新版顶部工具条：每个按钮「彩色线描图标在上、文字在下」。
    // 图标由 makeToolbarIcon 动态绘制，配色克制以保持清新。
    struct TbSpec { QToolButton *btn; const char *icon; QColor color; };
    const QList<TbSpec> specs = {
        { ui->btnTbCommit,   "commit", QColor(0x16, 0xa3, 0x4a) },  // 绿
        { ui->btnTbPull,     "pull",   QColor(0x2f, 0x6f, 0xed) },  // 蓝
        { ui->btnTbPush,     "push",   QColor(0x2f, 0x6f, 0xed) },  // 蓝
        { ui->btnTbFetch,    "fetch",  QColor(0x0e, 0xa5, 0xe9) },  // 天蓝
        { ui->btnTbPr,       "pr",     QColor(0xf5, 0x9e, 0x0b) },  // 琥珀
        { ui->btnTbBranch,   "branch", QColor(0x0d, 0x94, 0x88) },  // 青绿
        { ui->btnTbMerge,    "merge",  QColor(0x0d, 0x94, 0x88) },  // 青绿
        { ui->btnTbStash,    "stash",  QColor(0xf5, 0x9e, 0x0b) },  // 琥珀
        { ui->btnTbUndo,     "undo",     QColor(0x64, 0x74, 0x8b) },  // 灰蓝
        { ui->btnTbTags,     "tags",     QColor(0xf5, 0x9e, 0x0b) },  // 琥珀
        { ui->btnTbRemote,   "remote",   QColor(0x0e, 0xa5, 0xe9) },  // 天蓝
        { ui->btnTbSubmodule,"submodule",QColor(0x64, 0x74, 0x8b) },  // 灰蓝
        { ui->btnTbAiReview, "ai",       QColor(0x8b, 0x5c, 0xf6) },  // 紫
    };
    for (const TbSpec &s : specs) {
        s.btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        s.btn->setIcon(makeToolbarIcon(QString::fromLatin1(s.icon), s.color));
        s.btn->setIconSize(QSize(24, 24));
        s.btn->setCursor(Qt::PointingHandCursor);
    }

    ui->btnTbCommit->setObjectName(QStringLiteral("btnTbCommit"));

    connect(ui->btnTbCommit, &QToolButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            return;
        }
        // 聚焦提交输入框，方便直接填写提交信息
        ui->editCommitMessage->setFocus();
    });
    connect(ui->btnTbPull, &QToolButton::clicked, this, [this]() { ui->actionPull->trigger(); });
    connect(ui->btnTbPush, &QToolButton::clicked, this, [this]() { ui->actionPush->trigger(); });
    connect(ui->btnTbFetch, &QToolButton::clicked, this, [this]() { ui->actionFetch->trigger(); });
    connect(ui->btnTbBranch, &QToolButton::clicked, this, [this]() { ui->actionSwitchBranch->trigger(); });
    connect(ui->btnTbMerge, &QToolButton::clicked, this, [this]() { ui->actionMerge->trigger(); });
    connect(ui->btnTbStash, &QToolButton::clicked, this, &MainWindow::onStashAction);

    // ── 拉取请求：打开远端仓库网页创建 PR/MR ──
    connect(ui->btnTbPr, &QToolButton::clicked, this, [this]() { openPullRequestPage(); });

    // ── 撤销：提供两个安全选项的菜单 ──
    connect(ui->btnTbUndo, &QToolButton::clicked, this, [this]() { showUndoMenu(); });

    // ── 标签 / 远端 / 子模块：原导航栏迁移到工具条 ──
    connect(ui->btnTbTags, &QToolButton::clicked, this, [this]() { showTagsDialog(); });
    connect(ui->btnTbRemote, &QToolButton::clicked, this, [this]() { m_remoteAction->trigger(); });
    connect(ui->btnTbSubmodule, &QToolButton::clicked, this, [this]() { showSubmoduleInfo(); });

    // ── AI 审查 ──
    connect(ui->btnTbAiReview, &QToolButton::clicked, this, [this]() { runAiReview(); });

    // ── AI 对话 ──
    QToolButton *btnAiChat = new QToolButton(ui->frameToolStrip);
    btnAiChat->setText(QStringLiteral("AI 对话"));
    btnAiChat->setObjectName(QStringLiteral("btnTbAiChat"));
    btnAiChat->setToolTip(QStringLiteral("用自然语言操作 Git（如：帮我把 main 合并进来）"));
    btnAiChat->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    btnAiChat->setIcon(makeToolbarIcon(QStringLiteral("ai-chat"), QColor(0x8b, 0x5c, 0xf6)));
    btnAiChat->setIconSize(QSize(24, 24));
    btnAiChat->setCursor(Qt::PointingHandCursor);
    auto *toolStripLayout = qobject_cast<QHBoxLayout *>(ui->frameToolStrip->layout());
    if (toolStripLayout != nullptr) {
        // 在 AI 审查按钮之后、spacer 之前插入
        int spacerIdx = toolStripLayout->indexOf(
            toolStripLayout->itemAt(toolStripLayout->count() - 1)->widget());
        if (spacerIdx < 0) spacerIdx = toolStripLayout->count() - 1;
        toolStripLayout->insertWidget(spacerIdx, btnAiChat);
    }
    connect(btnAiChat, &QToolButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            return;
        }
        ConversationalGitDialog dlg(m_currentRepoPath, this);
        dlg.exec();
        onRefreshFileStatus();
    });

    // ── AI 调解冲突 ──
    QToolButton *btnAiConflict = new QToolButton(ui->frameToolStrip);
    btnAiConflict->setText(QStringLiteral("AI 调解"));
    btnAiConflict->setObjectName(QStringLiteral("btnTbAiConflict"));
    btnAiConflict->setToolTip(QStringLiteral("AI 智能调解合并冲突"));
    btnAiConflict->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    btnAiConflict->setIcon(makeToolbarIcon(QStringLiteral("ai-conflict"), QColor(0x8b, 0x5c, 0xf6)));
    btnAiConflict->setIconSize(QSize(24, 24));
    btnAiConflict->setCursor(Qt::PointingHandCursor);
    if (toolStripLayout != nullptr) {
        int spacerIdx = toolStripLayout->indexOf(
            toolStripLayout->itemAt(toolStripLayout->count() - 1)->widget());
        if (spacerIdx < 0) spacerIdx = toolStripLayout->count() - 1;
        toolStripLayout->insertWidget(spacerIdx, btnAiConflict);
    }
    connect(btnAiConflict, &QToolButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            return;
        }
        if (!GitService::isMergeInProgress(m_currentRepoPath)) {
            QMessageBox::information(this,
                                     QStringLiteral("没有冲突"),
                                     QStringLiteral("当前没有未完成的合并或冲突。\n"
                                                    "请先执行 Merge 或 Pull 产生冲突后再使用此功能。"));
            return;
        }
        ConflictResolveDialog dlg(m_currentRepoPath, QStringLiteral("合并分支"), this);
        if (dlg.exec() == QDialog::Accepted) {
            refreshStatusBar(QStringLiteral("AI 冲突调解完成"));
            onRefreshFileStatus();
        }
    });

    // ── AI 语义 Diff ──
    QToolButton *btnAiSemantic = new QToolButton(ui->frameToolStrip);
    btnAiSemantic->setText(QStringLiteral("AI 语义"));
    btnAiSemantic->setObjectName(QStringLiteral("btnTbAiSemantic"));
    btnAiSemantic->setToolTip(QStringLiteral("AI 语义级 Diff：理解代码变更意图而非行级差异"));
    btnAiSemantic->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    btnAiSemantic->setIcon(makeToolbarIcon(QStringLiteral("ai-semantic"), QColor(0x8b, 0x5c, 0xf6)));
    btnAiSemantic->setIconSize(QSize(24, 24));
    btnAiSemantic->setCursor(Qt::PointingHandCursor);
    if (toolStripLayout != nullptr) {
        int spacerIdx = toolStripLayout->indexOf(
            toolStripLayout->itemAt(toolStripLayout->count() - 1)->widget());
        if (spacerIdx < 0) spacerIdx = toolStripLayout->count() - 1;
        toolStripLayout->insertWidget(spacerIdx, btnAiSemantic);
    }
    connect(btnAiSemantic, &QToolButton::clicked, this, [this]() {
        onSemanticDiff();
    });
}


void MainWindow::setupHeaderBar()
{
    // 仓库下拉：最近仓库 + 打开 / 克隆
    connect(ui->btnHeaderRepo, &QToolButton::clicked, this, [this]() {
        QMenu menu(this);
        QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
        const QStringList repos = settings.value(QStringLiteral("recentRepos")).toStringList();
        if (!repos.isEmpty()) {
            for (const QString &repo : repos) {
                QAction *act = menu.addAction(repo);
                connect(act, &QAction::triggered, this, [this, repo]() {
                    const QFileInfo gitDir(QStringLiteral("%1/.git").arg(repo));
                    if (!gitDir.exists()) {
                        QMessageBox::warning(this, QStringLiteral("仓库不存在"),
                            QStringLiteral("%1 中的 .git 已不存在。").arg(repo));
                        return;
                    }
                    m_currentRepoPath = repo;
                    onRefreshFileStatus();
                    loadCommitHistory();
                    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
                    ui->frameCommitBar->setVisible(true);
                    updateHeaderInfo();
                    refreshStatusBar(QStringLiteral("已打开仓库"));
                });
            }
            menu.addSeparator();
        }
        connect(menu.addAction(QStringLiteral("打开本地仓库…")), &QAction::triggered,
                this, &MainWindow::openRepositoryPrototype);
        connect(menu.addAction(QStringLiteral("克隆远程仓库…")), &QAction::triggered,
                this, &MainWindow::cloneRepositoryPrototype);
        menu.exec(ui->btnHeaderRepo->mapToGlobal(QPoint(0, ui->btnHeaderRepo->height())));
    });

    // 分支下拉：切换分支
    connect(ui->btnHeaderBranch, &QToolButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                     QStringLiteral("请先打开一个 Git 仓库。"));
            return;
        }
        QVector<GitService::BranchInfo> branches;
        QString hint;
        if (!GitService::listBranches(m_currentRepoPath, &branches, &hint).success) {
            return;
        }
        QMenu menu(this);
        for (const GitService::BranchInfo &b : branches) {
            if (b.isRemote) {
                continue;
            }
            QAction *act = menu.addAction(b.isCurrent ? QStringLiteral("● %1").arg(b.name) : b.name);
            const QString name = b.name;
            connect(act, &QAction::triggered, this, [this, name]() {
                const GitService::Result r = GitService::switchBranch(m_currentRepoPath, name);
                if (r.success) {
                    onRefreshFileStatus();
                    updateHeaderInfo();
                    refreshStatusBar(QStringLiteral("已切换到分支：%1").arg(name));
                } else {
                    QMessageBox::warning(this, QStringLiteral("切换失败"), r.standardError);
                }
            });
        }
        menu.addSeparator();
        connect(menu.addAction(QStringLiteral("分支管理…")), &QAction::triggered,
                this, [this]() { ui->actionSwitchBranch->trigger(); });
        menu.exec(ui->btnHeaderBranch->mapToGlobal(QPoint(0, ui->btnHeaderBranch->height())));
    });

    // 设置按钮
    connect(ui->btnHeaderSettings, &QToolButton::clicked, this, [this]() {
        QMenu menu(this);
        menu.addAction(ui->actionAiSettings);
        menu.addAction(ui->actionPreferences);
        menu.addSeparator();
        menu.addAction(ui->actionHelpDocs);
        menu.addAction(ui->actionAbout);
        menu.addSeparator();
        menu.addAction(ui->actionExitApp);
        menu.exec(ui->btnHeaderSettings->mapToGlobal(QPoint(0, ui->btnHeaderSettings->height())));
    });

    // 顶部搜索框与文件搜索联动
    connect(ui->editHeaderSearch, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (ui->editFileSearch->text() != text) {
            ui->editFileSearch->setText(text);
        }
    });
}

void MainWindow::updateHeaderInfo()
{
    if (m_currentRepoPath.isEmpty()) {
        ui->btnHeaderRepo->setText(QStringLiteral("仓库：-"));
        ui->btnHeaderBranch->setText(QStringLiteral("␹ -"));
        return;
    }
    const QString repoName = QFileInfo(m_currentRepoPath).fileName();
    ui->btnHeaderRepo->setText(QStringLiteral("\U0001F4C1 %1").arg(repoName));
    const QString branch = GitService::getCurrentBranch(m_currentRepoPath);
    ui->btnHeaderBranch->setText(QStringLiteral("␹ %1").arg(branch.isEmpty()
                                     ? QStringLiteral("(detached)") : branch));
}

void MainWindow::openPullRequestPage()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    QVector<GitService::RemoteInfo> remotes;
    QString hint;
    if (!GitService::listRemotes(m_currentRepoPath, &remotes, &hint).success || remotes.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("没有远端仓库"),
                             QStringLiteral("当前仓库没有配置远端，无法打开拉取请求页面。"));
        return;
    }
    // 将 git 远端地址规范化为 https 网页地址
    QString url = remotes.first().pushUrl.isEmpty()
                      ? remotes.first().fetchUrl : remotes.first().pushUrl;
    if (url.startsWith(QStringLiteral("git@"))) {
        // git@host:owner/repo.git -> https://host/owner/repo
        url.remove(0, 4);
        const int colon = url.indexOf(QLatin1Char(':'));
        if (colon > 0) {
            url = QStringLiteral("https://%1/%2").arg(url.left(colon), url.mid(colon + 1));
        }
    }
    if (url.endsWith(QStringLiteral(".git"))) {
        url.chop(4);
    }
    if (!url.startsWith(QStringLiteral("http"))) {
        QMessageBox::information(this, QStringLiteral("无法解析远端地址"),
                                 QStringLiteral("远端地址：%1").arg(url));
        return;
    }
    QDesktopServices::openUrl(QUrl(url));
    refreshStatusBar(QStringLiteral("已打开远端页面创建拉取请求"));
}

void MainWindow::showUndoMenu()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    QMenu menu(this);
    QAction *undoLast = menu.addAction(QStringLiteral("撤销上次提交（保留改动，soft reset）"));
    QAction *redoUndo = nullptr;
    if (!m_preUndoHeadHash.isEmpty()) {
        redoUndo = menu.addAction(QStringLiteral("恢复上次撤销（← %1）").arg(m_preUndoHeadHash.left(7)));
    }
    menu.addSeparator();
    QAction *actRollback = menu.addAction(QStringLiteral("回退到指定版本..."));
    menu.addSeparator();
    QAction *discardAll = menu.addAction(QStringLiteral("丢弃全部工作区改动（危险）"));
    QAction *chosen = menu.exec(ui->btnTbUndo->mapToGlobal(QPoint(0, ui->btnTbUndo->height())));

    if (chosen == actRollback) {
        showHistoryView();
        // 在提交历史中高亮当前 HEAD 所在的条目
        const GitService::Result headResult = GitService::runGitCommand(
            m_currentRepoPath, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        const QString headHash = headResult.success ? headResult.standardOutput.trimmed() : QString();
        if (!headHash.isEmpty()) {
            for (int i = 0; i < ui->treeHistory->topLevelItemCount(); ++i) {
                QTreeWidgetItem *histItem = ui->treeHistory->topLevelItem(i);
                if (histItem == nullptr) continue;
                QString h = histItem->data(0, CommitRole::Hash).toString();
                if (h.isEmpty()) {
                    h = histItem->data(0, Qt::UserRole).toString();
                }
                if (h == headHash) {
                    ui->treeHistory->setCurrentItem(histItem);
                    ui->treeHistory->scrollToItem(histItem);
                    break;
                }
            }
        }
        refreshStatusBar(QStringLiteral("请在提交历史中选择一个版本，右键选择回退"));
        return;
    }

    if (chosen == undoLast) {
        const QMessageBox::StandardButton c = QMessageBox::question(this,
            QStringLiteral("确认撤销提交"),
            QStringLiteral("将执行 git reset --soft HEAD~1，撤销最近一次提交但保留改动。继续吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (c != QMessageBox::Yes) {
            return;
        }
        // ── 保存撤销前的 HEAD，用于后续恢复 ──
        const GitService::Result headRet = GitService::runGitCommand(
            m_currentRepoPath, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        const QString preHash = headRet.success ? headRet.standardOutput.trimmed() : QString();

        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            QStringList{QStringLiteral("reset"), QStringLiteral("--soft"), QStringLiteral("HEAD~1")});
        if (r.success) {
            m_preUndoHeadHash = preHash;
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已撤销上次提交（改动已保留）"));
        } else {
            m_preUndoHeadHash.clear();
            QMessageBox::warning(this, QStringLiteral("撤销失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    } else if (chosen == redoUndo && redoUndo) {
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            QStringList{QStringLiteral("reset"), QStringLiteral("--soft"), m_preUndoHeadHash});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已恢复上次撤销前的状态"));
        } else {
            QMessageBox::warning(this, QStringLiteral("恢复失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
        m_preUndoHeadHash.clear();
    } else if (chosen == discardAll) {
        const QMessageBox::StandardButton c = QMessageBox::question(this,
            QStringLiteral("确认丢弃全部改动"),
            QStringLiteral("将执行 git checkout -- . 丢弃所有已跟踪文件的改动，此操作不可撤销。继续吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (c != QMessageBox::Yes) {
            return;
        }
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            QStringList{QStringLiteral("checkout"), QStringLiteral("--"), QStringLiteral(".")});
        if (r.success) {
            onRefreshFileStatus();
            refreshStatusBar(QStringLiteral("已丢弃全部工作区改动"));
        } else {
            QMessageBox::warning(this, QStringLiteral("丢弃失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    }
}

void MainWindow::runAiReview()
{
    if (m_currentRepoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("请先打开仓库"));
        return;
    }

    QStringList changedFiles;
    QStringList fileDiffs;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!'))
            continue;
        if (s.xStatus.isSpace() && s.yStatus.isSpace())
            continue;
        changedFiles << QStringLiteral("%1 (%2)").arg(s.path, describeStatus(s));
        // 同时获取 工作区 diff 和 暂存区 diff
        QString workDiff = GitService::runGitCommand(
            m_currentRepoPath,
            {QStringLiteral("diff"), QStringLiteral("-U5"), QStringLiteral("--"), s.path},
            10000).standardOutput;
        QString stagedDiff = GitService::runGitCommand(
            m_currentRepoPath,
            {QStringLiteral("diff"), QStringLiteral("--cached"), QStringLiteral("-U5"), QStringLiteral("--"), s.path},
            10000).standardOutput;
        QString diff;
        if (!stagedDiff.trimmed().isEmpty())
            diff += QStringLiteral("--- 暂存区变更 ---\n%1").arg(stagedDiff);
        if (!workDiff.trimmed().isEmpty())
            diff += QStringLiteral("--- 工作区变更 ---\n%1").arg(workDiff);
        if (!diff.isEmpty())
            fileDiffs << QStringLiteral("=== %1 ===\n%2").arg(s.path, diff);
    }

    if (changedFiles.isEmpty()) {
        refreshStatusBar(QStringLiteral("没有变更文件可供审查"));
        return;
    }

    QString apiUrl = getAIApiUrl();
    QString apiKey = getAIApiKey();
    QString model  = getAIModel();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("AI 未配置"),
            QStringLiteral("请先在 设置 → AI 设置 中填写 API 信息并保存。"));
        return;
    }

    QString prompt = QStringLiteral(
        "你是一个代码审查助手。审查以下代码变更，检查：\n"
        "1. 遗留调试代码（TODO、FIXME、注释掉的代码）\n"
        "2. 安全风险（硬编码密码、SQL注入等）\n"
        "3. 逻辑错误（空指针、数组越界等）\n"
        "4. 性能问题\n"
        "5. 代码风格\n\n"
        "按格式输出：\n"
        "[CRITICAL] 问题描述\n[WARNING] 问题描述\n[SUGGESTION] 问题描述\n\n"
        "变更文件：\n%1\n\n"
        "文件差异 / 内容：\n%2")
        .arg(changedFiles.join(QStringLiteral("\n")),
             fileDiffs.join(QStringLiteral("\n\n")));

    refreshStatusBar(QStringLiteral("AI 审查中..."));

    QString result = askAI(apiUrl, apiKey, model, prompt, getAITimeout() * 1000);

    if (result.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("审查失败"),
            QStringLiteral("AI 调用失败，请检查网络和 AI 设置。"));
        refreshStatusBar(QStringLiteral("AI 审查失败"));
        return;
    }
    refreshStatusBar(QStringLiteral("AI 代码审查完成"));

    // ── 用和 AI 对话同款风格显示审查结果 ──
    auto *dlg = new QDialog(this);
    dlg->setWindowTitle(QStringLiteral("AI 代码审查结果"));
    dlg->resize(760, 640);
    dlg->setWindowFlags(dlg->windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(dlg);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 标题
    auto *header = new QLabel(
        QStringLiteral("🔍 AI 代码审查 — %1 个文件").arg(changedFiles.size()), dlg);
    header->setStyleSheet(QStringLiteral(
        "QLabel { font-size:15px; font-weight:700; color:#111827; "
        "padding:16px 16px 4px 16px; background:#f0f2f5; }"));
    root->addWidget(header);

    auto *statusLbl = new QLabel(QStringLiteral("✅ 审查完成"), dlg);
    statusLbl->setStyleSheet(QStringLiteral(
        "QLabel { color:#6b7280; font-size:13px; padding:0 16px 8px 16px; "
        "background:#f0f2f5; }"));
    root->addWidget(statusLbl);

    // 滚动区域
    auto *scroll = new QScrollArea(dlg);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background:#f0f2f5; border:none; }"));
    auto *container = new QWidget(scroll);
    auto *cl = new QVBoxLayout(container);
    cl->setSpacing(10);
    cl->setContentsMargins(14, 4, 14, 14);
    cl->addStretch();
    scroll->setWidget(container);
    root->addWidget(scroll, 1);

    // 底部关闭按钮
    auto *btnFrame = new QFrame(dlg);
    btnFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-top:1px solid #e3e8ef; }"));
    auto *btnBar = new QHBoxLayout(btnFrame);
    btnBar->setContentsMargins(14, 10, 14, 10);
    btnBar->addStretch();
    auto *closeBtn = new QPushButton(QStringLiteral("关闭"), btnFrame);
    closeBtn->setMinimumHeight(36);
    closeBtn->setMinimumWidth(72);
    closeBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#2f6fed; color:#fff; font-weight:600; "
        "border:none; border-radius:10px; padding:6px 20px; font-size:13px; }"
        "QPushButton:hover { background:#1d5fe0; }"));
    btnBar->addWidget(closeBtn);
    root->addWidget(btnFrame);
    connect(closeBtn, &QPushButton::clicked, dlg, &QDialog::accept);

    // 解析审查结果，按严重程度分开
    auto stripMarkdown = [](QString s) -> QString {
        // 去掉 **加粗**、*斜体*、`行内代码`、~~删除线~~ 等 markdown 标记
        s.remove(QRegularExpression(QStringLiteral("\\*\\*|\\*|`|~~|__")));
        // 去掉行首的 - 和数字序号（如 "1. "）
        s.remove(QRegularExpression(QStringLiteral("^[\\s]*[-\\d]+[\\.\\、\\)]\\s*")));
        return s.trimmed();
    };

    QStringList criticals, warnings, suggestions, others;
    const QStringList lines = result.split(QLatin1Char('\n'));
    QStringList *target = &others;
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (t.startsWith(QLatin1String("[CRITICAL]"), Qt::CaseInsensitive)
            || t.startsWith(QLatin1String("[CRITICAL]"), Qt::CaseInsensitive)) {
            criticals << stripMarkdown(t.mid(QStringLiteral("[CRITICAL]").size()));
            target = &criticals;
        } else if (t.startsWith(QLatin1String("[WARNING]"), Qt::CaseInsensitive)
                   || t.startsWith(QLatin1String("[WARN]"), Qt::CaseInsensitive)) {
            warnings << stripMarkdown(t.mid(QStringLiteral("[WARNING]").size()));
            target = &warnings;
        } else if (t.startsWith(QLatin1String("[SUGGESTION]"), Qt::CaseInsensitive)
                   || t.startsWith(QLatin1String("[SUG]"), Qt::CaseInsensitive)) {
            suggestions << stripMarkdown(t.mid(QStringLiteral("[SUGGESTION]").size()));
            target = &suggestions;
        } else {
            if (!t.isEmpty()) target->append(stripMarkdown(t));
        }
    }

    auto addCard = [&](const QString &title, const QString &icon,
                        const QStringList &items, const QString &accent,
                        bool isWarning) {
        if (items.isEmpty()) return;
        // 移除末尾 stretch
        if (cl->count() > 0) {
            QLayoutItem *last = cl->itemAt(cl->count() - 1);
            if (last->spacerItem()) { cl->removeItem(last); delete last; }
        }
        auto *card = new QFrame(container);
        card->setFrameShape(QFrame::NoFrame);
        QString bc = isWarning ? QStringLiteral("#f0c060") : QStringLiteral("#e3e8ef");
        card->setStyleSheet(QStringLiteral(
            "QFrame { background:#ffffff; border:1px solid %1; border-radius:12px; }").arg(bc));
        auto *cardL = new QVBoxLayout(card);
        cardL->setContentsMargins(16, 14, 16, 14);
        cardL->setSpacing(8);
        auto *tl = new QLabel(QStringLiteral("%1 %2 (%3)").arg(icon, title).arg(items.size()), card);
        tl->setStyleSheet(QStringLiteral(
            "QLabel { font-weight:700; font-size:12px; color:%1; "
            "background:transparent; border:none; }").arg(accent));
        cardL->addWidget(tl);
        for (const QString &item : items) {
            auto *il = new QLabel(item, card);
            il->setWordWrap(true);
            il->setStyleSheet(QStringLiteral(
                "QLabel { font-size:14px; color:#1f2a37; line-height:1.6; "
                "background:transparent; border:none; padding:4px 0 0 0; }"));
            cardL->addWidget(il);
        }
        cl->addWidget(card);
        cl->addStretch();
    };

    // 按严重程度从高到低显示
    addCard(QStringLiteral("严重问题"), QStringLiteral("🔴"), criticals,
            QStringLiteral("#b31d28"), true);
    addCard(QStringLiteral("潜在风险"), QStringLiteral("🟡"), warnings,
            QStringLiteral("#b88a00"), true);
    addCard(QStringLiteral("改进建议"), QStringLiteral("💡"), suggestions,
            QStringLiteral("#ea580c"), false);
    addCard(QStringLiteral("其他说明"), QStringLiteral("📄"), others,
            QStringLiteral("#6b7280"), false);

    QTimer::singleShot(50, scroll, [scroll]() {
        scroll->verticalScrollBar()->setValue(
            scroll->verticalScrollBar()->maximum());
    });

    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->exec();
}

void MainWindow::onSemanticDiff()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }

    // 获取当前选中的文件
    QString filePath;
    if (ui->treeFiles != nullptr) {
        QTreeWidgetItem *item = ui->treeFiles->currentItem();
        if (item != nullptr) {
            const QString kind = item->data(0, KindRole).toString();
            if (kind == QStringLiteral("file")) {
                filePath = item->data(0, FullPathRole).toString();
            }
        }
    }

    if (filePath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选中文件"),
                                 QStringLiteral("请先在左侧文件列表中点击选中一个文件。"));
        return;
    }

    bool isClean = true;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.path == filePath && (!s.xStatus.isSpace() || !s.yStatus.isSpace())) {
            isClean = false;
            break;
        }
    }

    if (isClean) {
        QMessageBox::information(this, QStringLiteral("无变更"),
                                 QStringLiteral("该文件没有变更。\n\n"
                                                "语义 Diff 分析的是代码变更的意图和影响，"
                                                "对无变更的文件没有意义。"));
        return;
    }

    QString diffContent;
    GitService::Result diffResult = GitService::getFileDiff(m_currentRepoPath, filePath, false);
    if (diffResult.success && !diffResult.standardOutput.isEmpty()) {
        diffContent = diffResult.standardOutput;
    } else {
        diffResult = GitService::getFileDiff(m_currentRepoPath, filePath, true);
        if (diffResult.success && !diffResult.standardOutput.isEmpty()) {
            diffContent = diffResult.standardOutput;
        }
    }

    if (diffContent.trimmed().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("无 Diff"),
                                 QStringLiteral("无法获取该文件的 diff。\n\n"
                                                "语义 Diff 分析的是 git diff 内容，\n"
                                                "对于无 diff 的文件（如未跟踪新文件）没有意义。\n"
                                                "请对已修改的文件使用此功能。"));
        return;
    }

    SemanticDiffDialog dlg(filePath, diffContent, m_currentRepoPath, this);
    dlg.exec();
    refreshStatusBar(QStringLiteral("AI 语义 Diff 完成：%1").arg(filePath));
}

void MainWindow::showTagsDialog()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("标签管理"));
    dialog.resize(440, 360);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(QStringLiteral("标签列表："), &dialog));
    auto *list = new QListWidget(&dialog);
    layout->addWidget(list);

    auto refreshTags = [&]() {
        list->clear();
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            QStringList{QStringLiteral("tag"), QStringLiteral("--sort=-creatordate")});
        const QStringList tags = r.standardOutput.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        if (tags.isEmpty()) {
            list->addItem(QStringLiteral("（暂无标签）"));
        } else {
            for (const QString &t : tags) {
                list->addItem(t.trimmed());
            }
        }
    };
    refreshTags();

    auto *btnLayout = new QHBoxLayout();
    auto *createBtn = new QPushButton(QStringLiteral("在 HEAD 新建标签"), &dialog);
    auto *closeBtn = new QPushButton(QStringLiteral("关闭"), &dialog);
    btnLayout->addWidget(createBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(closeBtn);
    layout->addLayout(btnLayout);

    connect(createBtn, &QPushButton::clicked, &dialog, [&]() {
        bool ok = false;
        const QString name = QInputDialog::getText(&dialog, QStringLiteral("新建标签"),
            QStringLiteral("标签名："), QLineEdit::Normal, QString(), &ok);
        if (!ok || name.trimmed().isEmpty()) {
            return;
        }
        const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
            QStringList{QStringLiteral("tag"), name.trimmed()});
        if (r.success) {
            refreshTags();
            refreshStatusBar(QStringLiteral("已创建标签：%1").arg(name.trimmed()));
        } else {
            QMessageBox::warning(&dialog, QStringLiteral("创建失败"),
                r.standardError.isEmpty() ? r.standardOutput : r.standardError);
        }
    });
    connect(closeBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

void MainWindow::showSubmoduleInfo()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    const GitService::Result r = GitService::runGitCommand(m_currentRepoPath,
        QStringList{QStringLiteral("submodule"), QStringLiteral("status")});
    const QString out = r.standardOutput.trimmed();
    QMessageBox::information(this, QStringLiteral("子模块"),
        out.isEmpty() ? QStringLiteral("当前仓库没有子模块。") : out);
}

void MainWindow::setupWorkspaceHeader()
{
    // Workspace header is reserved for adding a branch/repo badge bar
    // above the splitter in pageWorkspace. Currently the statusBar
    // serves this purpose.
}

void MainWindow::populateHistoryView()
{
    refreshHistoryView();
    refreshGraphView();
}

void MainWindow::refreshGraphView()
{
    if (m_graphView == nullptr) {
        return;
    }

    if (m_currentRepoPath.isEmpty()) {
        m_graphView->setPlainText(QString());
        return;
    }

    QStringList args;
    args.append(QStringLiteral("log"));
    args.append(QStringLiteral("--graph"));
    args.append(QStringLiteral("--all"));
    args.append(QStringLiteral("--pretty=format:%C(auto)%h%d %s %C(dim green)(%ar) %C(dim white)<%an>"));
    args.append(QStringLiteral("--max-count=50"));

    const GitService::Result result = GitService::runGitCommand(m_currentRepoPath, args);
    if (result.success) {
        m_graphView->setPlainText(result.standardOutput);
    } else {
        m_graphView->setPlainText(
            QStringLiteral("（无法获取分支图谱：%1）").arg(result.standardError));
    }
}

void MainWindow::refreshHistoryView()
{
    // Delegates to merge2.0's structured API implementation.
    loadCommitHistory();
}

void MainWindow::setupPrototypeData()
{
    // Prototype data is no longer needed — real Git integration is active.
}

void MainWindow::adjustWindowForPage(int index)
{
    QWidget *welcome = ui->pageWelcome;
    QWidget *workspace = ui->pageWorkspace;
    if (welcome == nullptr || workspace == nullptr) {
        return;
    }

    const bool onWelcome = (ui->stackedMain->widget(index) == welcome);
    if (onWelcome) {
        // 让隐藏的工作区页不再撑起窗口的最小尺寸，欢迎页才能收缩到刚好放下卡片。
        workspace->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        setMinimumSize(0, 0);
        // 依据欢迎页布局的自然尺寸（卡片 + 少量留白）收缩窗口。
        const QSize hint = welcome->sizeHint();
        const int w = qMax(hint.width(), 560) + 48;
        const int h = hint.height() + statusBar()->sizeHint().height() + 24;
        resize(w, h);
    } else {
        // 进入工作区：恢复正常尺寸策略与标准窗口大小。
        workspace->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        setMinimumSize(0, 0);
        resize(1360, 860);
    }
}

void MainWindow::switchToWelcomeState()
{
    ui->stackedMain->setCurrentWidget(ui->pageWelcome);
    ui->frameCommitBar->setVisible(false);
}

void MainWindow::switchToRepositoryState(const QString &repoPath, const QString &branchName)
{
    m_currentRepoPath = repoPath;
    m_currentBranch = branchName;
    onRefreshFileStatus();
    loadCommitHistory();
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(true);
}

void MainWindow::showHistoryView()
{
    // 历史カラム常时显示，聚焦即可。
    if (ui->treeHistory != nullptr) {
        ui->treeHistory->setFocus();
    }
}

void MainWindow::showFilePreview(const QString &fileName)
{
    if (ui->textDiffView == nullptr) {
        return;
    }

    const QString fullPath = m_currentRepoPath + QStringLiteral("/") + fileName;
    QFile file(fullPath);
    if (file.open(QFile::ReadOnly | QFile::Text)) {
        ui->textDiffView->setPlainText(file.readAll());
        file.close();
    } else {
        ui->textDiffView->setPlainText(QStringLiteral("（无法读取文件：%1）").arg(fullPath));
    }
}

void MainWindow::refreshFileList()
{
    // Delegates to refreshFileTree for the real Git implementation.
    refreshFileTree();
}

void MainWindow::refreshCommitPanelState()
{
    const bool hasRepo = !m_currentRepoPath.isEmpty();
    ui->editCommitMessage->setEnabled(hasRepo);
    ui->buttonCommit->setEnabled(hasRepo);
    ui->buttonGenerateMessage->setEnabled(hasRepo);
}

void MainWindow::openBranchDialog()
{
    if (m_currentRepoPath.isEmpty()) {
        return;
    }
    BranchDialog dialog(m_currentRepoPath, this);
    if (dialog.exec() == QDialog::Accepted) {
        onRefreshFileStatus();
    }
}

void MainWindow::openAiSettingsDialog()
{
    AiSettingsDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        saveAIConfig(dialog.apiUrl(), dialog.apiKey(),
                     dialog.modelName(), dialog.timeout());
        refreshStatusBar(QStringLiteral("AI 设置已保存"));
    }
}

void MainWindow::openBackgroundDialog()
{
    BackgroundDialog dialog(this);
    dialog.exec();
}

void MainWindow::openHelpDialog()
{
    HelpDialog dialog(this);
    dialog.exec();
}

void MainWindow::openRemoteMenu()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未打开仓库"),
                                 QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    RemoteDialog dialog(m_currentRepoPath, this);
    dialog.exec();
}

void MainWindow::refreshWorkspaceStatusPrototype()
{
    onRefreshFileStatus();
}

void MainWindow::addRemotePrototype()
{
    // Handled by RemoteDialog
}

void MainWindow::removeRemotePrototype()
{
    // Handled by RemoteDialog
}

bool MainWindow::bindRemoteBranchPrototype()
{
    return ensureRemoteBranchBinding();
}

bool MainWindow::ensureRemoteBranchBinding()
{
    if (m_currentRepoPath.isEmpty()) {
        return false;
    }
    const QString upstream = GitService::getCurrentUpstream(m_currentRepoPath);
    m_hasUpstreamBinding = !upstream.isEmpty();
    return m_hasUpstreamBinding;
}

void MainWindow::toggleFileSelection(QListWidgetItem *item)
{
    Q_UNUSED(item);
    // Handled by QTreeWidget itemClicked in the new implementation.
}

QIcon MainWindow::makeStatusIcon(FileState state, bool selected) const
{
    const int size = 16;
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    QColor fillColor;
    // 轮廓与对勾使用系统文本色，深浅主题下均可见。
    const QColor borderColor = palette().color(QPalette::WindowText);
    const QColor accent = palette().color(QPalette::Highlight);

    switch (state) {
    case FileState::Modified:
        fillColor = accent;
        fillColor.setAlpha(selected ? 255 : 120);
        break;
    case FileState::Untracked:
        fillColor = accent;
        fillColor.setAlpha(selected ? 160 : 80);
        break;
    case FileState::Clean:
        fillColor = Qt::transparent;
        break;
    }

    p.setPen(QPen(borderColor, 1.5));
    p.setBrush(fillColor);
    p.drawEllipse(QPointF(size / 2.0, size / 2.0), size / 2.0 - 2, size / 2.0 - 2);

    if (selected) {
        p.setPen(QPen(borderColor, 2));
        p.drawLine(QPointF(size * 0.3, size * 0.5), QPointF(size * 0.45, size * 0.65));
        p.drawLine(QPointF(size * 0.45, size * 0.65), QPointF(size * 0.7, size * 0.35));
    }

    p.end();
    return QIcon(pix);
}

QIcon MainWindow::makeGitStatusIcon(const GitService::FileStatus &status) const
{
    const int sz = 14;
    QPixmap pix(sz, sz);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    const QChar x = status.xStatus.toUpper();
    const QChar y = status.yStatus.toUpper();

    // 无变更 / 默认空心圈使用系统占位色，随主题变化。
    const QColor neutralOutline = palette().color(QPalette::PlaceholderText);

    // Unmodified (clean tracked)
    if (status.xStatus.isSpace() && status.yStatus.isSpace()) {
        p.setPen(QPen(neutralOutline, 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Untracked: green
    if (x == QLatin1Char('?') && y == QLatin1Char('?')) {
        p.setPen(QPen(QColor(0x2d, 0x6a, 0x1e), 1.2));
        p.setBrush(QColor(0xd5, 0xf5, 0xc2));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.setPen(QPen(QColor(0x2d, 0x6a, 0x1e), 1.8));
        p.drawLine(QPointF(sz * 0.3, sz * 0.5), QPointF(sz * 0.43, sz * 0.63));
        p.drawLine(QPointF(sz * 0.43, sz * 0.63), QPointF(sz * 0.7, sz * 0.35));
        p.end();
        return QIcon(pix);
    }

    // Conflict: red
    if (x == QLatin1Char('U') || y == QLatin1Char('U')
        || (x == QLatin1Char('A') && y == QLatin1Char('A'))
        || (x == QLatin1Char('D') && y == QLatin1Char('D'))) {
        p.setPen(QPen(QColor(0xcb, 0x55, 0x21), 1.5));
        p.setBrush(QColor(0xf6, 0xd0, 0xff));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Modified: yellow
    if (x == QLatin1Char('M') || y == QLatin1Char('M')) {
        p.setPen(QPen(QColor(0xb8, 0x8a, 0x00), 1.2));
        p.setBrush(QColor(0xff, 0xe9, 0x5c));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Added: cyan/teal
    if (x == QLatin1Char('A') || y == QLatin1Char('A')) {
        p.setPen(QPen(QColor(0x1a, 0x7a, 0x7a), 1.2));
        p.setBrush(QColor(0xa8, 0xe5, 0xe5));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Deleted: gray
    if (x == QLatin1Char('D') || y == QLatin1Char('D')) {
        p.setPen(QPen(QColor(0x88, 0x88, 0x88), 1.2));
        p.setBrush(QColor(0xe0, 0xe0, 0xe0));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Renamed: light purple
    if (x == QLatin1Char('R') || y == QLatin1Char('R')) {
        p.setPen(QPen(QColor(0x8a, 0x5c, 0xaa), 1.2));
        p.setBrush(QColor(0xf0, 0xe0, 0xf8));
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
        p.end();
        return QIcon(pix);
    }

    // Default: hollow
    p.setPen(QPen(neutralOutline, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), sz / 2.0 - 2, sz / 2.0 - 2);
    p.end();
    return QIcon(pix);
}

QString MainWindow::formatFileEntryText(const FileEntry &entry) const
{
    return entry.name;
}

int MainWindow::findFileIndexByName(const QString &fileName) const
{
    for (int i = 0; i < m_files.size(); ++i) {
        if (m_files.at(i).name == fileName) {
            return i;
        }
    }
    return -1;
}

int MainWindow::selectedModifiedCount() const
{
    int count = 0;
    for (const auto &f : m_files) {
        if (f.selected && f.state == FileState::Modified) {
            ++count;
        }
    }
    return count;
}

int MainWindow::changedFileCount() const
{
    int count = 0;
    for (const auto &f : m_files) {
        if (f.state != FileState::Clean) {
            ++count;
        }
    }
    return count;
}