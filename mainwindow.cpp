#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "ai_helper.h"
#include "ai_settings_dialog.h"
#include "branch_dialog.h"
#include "clone_dialog.h"
#include "gitservice.h"
#include "help_dialog.h"
#include "merge_dialog.h"
#include "preferences_dialog.h"
#include "remote_dialog.h"

#include <QAction>
#include <QBrush>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QPushButton>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QTreeWidgetItem>
#include <QTreeWidget>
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
    , m_debounceTimer(nullptr)
    , m_repoLabel(nullptr)
    , m_statsLabel(nullptr)
    , m_operationLabel(nullptr)
{
    ui->setupUi(this);
    resize(1280, 820);

    m_remoteAction = new QAction(QStringLiteral("Remote"), this);
    ui->toolBarMain->insertAction(ui->actionPush, m_remoteAction);
    ui->actionSwitchBranch->setText(QStringLiteral("Branch"));

    m_refreshButton = new QPushButton(QStringLiteral("刷新"), this);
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

    // 防抖计时器：避免频繁/连续的焦点变化导致重复刷新。
    m_debounceTimer = new QTimer(this);
    m_debounceTimer->setSingleShot(true);
    m_debounceTimer->setInterval(300);

    if (ui->treeFiles != nullptr) {
        ui->treeFiles->setColumnCount(2);
        ui->treeFiles->setHeaderLabels(QStringList{QStringLiteral("路径"), QStringLiteral("状态")});
        ui->treeFiles->setRootIsDecorated(true);
        ui->treeFiles->setAlternatingRowColors(true);
        ui->treeFiles->setUniformRowHeights(true);
        ui->treeFiles->header()->setSectionResizeMode(PathColumn, QHeaderView::Stretch);
        ui->treeFiles->header()->setSectionResizeMode(StatusColumn, QHeaderView::ResizeToContents);
    }

    setupStatusBar();
    setupConnections();
    refreshFileTree();
    refreshStatusBar(QStringLiteral("未打开仓库"));

    ui->splitterMain->setSizes({420, 780});
    ui->frameCommitBar->setVisible(false);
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

        const GitService::Result result = GitService::pushBranch(
            m_currentRepoPath, remoteName, branch);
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
                                 QStringLiteral("已将分支「%1」推送到「%2」。")
                                     .arg(branch, remoteName));
        refreshStatusBar(QStringLiteral("已推送：%1 → %2").arg(branch, remoteName));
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
            QStringList names;
            for (const auto &r : remotes) {
                names.append(r.name);
            }
            bool ok = false;
            const QString selected = QInputDialog::getItem(
                this,
                QStringLiteral("选择远端"),
                QStringLiteral("请选择要获取更新的远端："),
                names,
                0,
                false,
                &ok);
            if (!ok || selected.isEmpty()) {
                return;
            }
            remoteName = selected;
        }

        const GitService::Result result = GitService::fetchRemote(m_currentRepoPath, remoteName);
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
                QMessageBox::warning(this,
                                     QStringLiteral("合并产生冲突"),
                                     QStringLiteral("合并「%1」时产生了冲突，请手动解决冲突后再提交。\n\n"
                                                    "冲突详情：\n%2")
                                         .arg(branch, errorMsg));
                refreshStatusBar(QStringLiteral("合并冲突：%1").arg(branch));
                onRefreshFileStatus();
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
            QStringList remoteNames;
            for (const auto &r : remotes) {
                remoteNames.append(r.name);
            }
            bool ok = false;
            const QString selected = QInputDialog::getItem(
                this,
                QStringLiteral("选择远端"),
                QStringLiteral("当前分支未设置上游跟踪，请选择拉取源远端："),
                remoteNames,
                0,
                false,
                &ok);
            if (!ok || selected.isEmpty()) {
                refreshStatusBar(QStringLiteral("已取消 Pull"));
                return;
            }
            remoteName = selected;
            remoteBranch = currentBranch;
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

        const GitService::Result result = GitService::pullBranch(
            m_currentRepoPath, remoteName, remoteBranch);

        if (!result.success) {
            QString errorMsg = result.standardError.trimmed();
            if (errorMsg.isEmpty()) {
                errorMsg = result.standardOutput.trimmed();
            }

            if (errorMsg.contains(QStringLiteral("CONFLICT"), Qt::CaseInsensitive)
                || errorMsg.contains(QStringLiteral("conflict"), Qt::CaseInsensitive)) {
                QMessageBox::warning(this,
                                     QStringLiteral("拉取产生冲突"),
                                     QStringLiteral("从「%1/%2」拉取时产生了冲突，请手动解决冲突后再提交。\n\n"
                                                    "冲突详情：\n%3")
                                         .arg(remoteName, remoteBranch, errorMsg));
                refreshStatusBar(QStringLiteral("Pull 冲突：%1/%2").arg(remoteName, remoteBranch));
                onRefreshFileStatus();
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
        PreferencesDialog dialog(this);
        dialog.exec();
    });
    connect(ui->actionHelpDocs, &QAction::triggered, this, [this]() {
        HelpDialog dialog(this);
        dialog.exec();
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this]() {
        QMessageBox::about(this,
                           QStringLiteral("关于 Git 智能客户端"),
                           QStringLiteral("Git 智能客户端：基于 git 命令行的简易仓库浏览工具。"));
    });
    // ── AI 生成提交信息 ──
    connect(ui->buttonGenerateMessage, &QPushButton::clicked, this, [this]() {
        if (m_currentRepoPath.isEmpty()) {
            refreshStatusBar(QStringLiteral("请先打开仓库"));
            return;
        }

        // 收集变更文件及其 diff
        QStringList changedFiles;
        QStringList fileDiffs;
        for (const GitService::FileStatus &s : m_cachedStatus) {
            if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!'))
                continue;
            if (s.xStatus.isSpace() && s.yStatus.isSpace())
                continue;
            changedFiles << QStringLiteral("%1 (%2)").arg(s.path, describeStatus(s));
            QString diff = getFileDiff(m_currentRepoPath, s.path);
            if (!diff.isEmpty())
                fileDiffs << QStringLiteral("=== %1 ===\n%2").arg(s.path, diff);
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
        if (m_currentRepoPath.isEmpty()) {
            refreshStatusBar(QStringLiteral("请先打开仓库"));
            return;
        }

        // 收集变更文件及其 diff
        QStringList changedFiles;
        QStringList fileDiffs;
        for (const GitService::FileStatus &s : m_cachedStatus) {
            if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!'))
                continue;
            if (s.xStatus.isSpace() && s.yStatus.isSpace())
                continue;
            changedFiles << QStringLiteral("%1 (%2)").arg(s.path, describeStatus(s));
            QString diff = getFileDiff(m_currentRepoPath, s.path);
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
                QStringLiteral("请先在 文件 → AI 设置 中填写 API 信息并保存。"));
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

        QString result = askAI(apiUrl, apiKey, model, prompt);

        if (result.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("审查失败"),
                QStringLiteral("AI 调用失败，请检查网络和 AI 设置。"));
            refreshStatusBar(QStringLiteral("AI 审查失败"));
        } else {
            QMessageBox::information(this, QStringLiteral("AI 代码审查结果"), result);
            refreshStatusBar(QStringLiteral("AI 代码审查完成"));
        }
    });

    connect(ui->buttonOpenRepoWelcome, &QPushButton::clicked, this, &MainWindow::openRepositoryPrototype);
    connect(ui->buttonInitRepoWelcome, &QPushButton::clicked, this, &MainWindow::initRepository);
    connect(ui->buttonCloneRepoWelcome, &QPushButton::clicked, this, &MainWindow::cloneRepositoryPrototype);
    connect(ui->buttonCommit, &QPushButton::clicked, this, &MainWindow::onCommit);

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
    if (ui->buttonClosePreview != nullptr) {
        connect(ui->buttonClosePreview, &QPushButton::clicked, this, &MainWindow::onCloseDiffView);
    }
    if (ui->buttonRefreshHistory != nullptr) {
        connect(ui->buttonRefreshHistory, &QPushButton::clicked,
                this, &MainWindow::onRefreshHistory);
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
    // 无变更的已跟踪文件
    if (status.xStatus.isSpace() && status.yStatus.isSpace()) {
        return QStringLiteral("无变更");
    }
    // 用 X/Y 的字符表达：X 表示暂存区变更，Y 表示工作树变更。
    QString xStr = status.xStatus.isSpace() ? QStringLiteral(" ") : QString(status.xStatus);
    QString yStr = status.yStatus.isSpace() ? QStringLiteral(" ") : QString(status.yStatus);
    return QStringLiteral("%1%2").arg(xStr, yStr);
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

    // 创建根节点（仓库名 + 分支）
    auto *rootItem = new QTreeWidgetItem(QStringList{rootTitle, QString()});
    rootItem->setData(PathColumn, FullPathRole, repo);
    rootItem->setData(PathColumn, KindRole, QStringLiteral("root"));
    rootItem->setExpanded(true);
    ui->treeFiles->addTopLevelItem(rootItem);

    // 辅助 lambda：创建分类节点并添加文件子项
    auto createCategoryNode = [&](QTreeWidgetItem *parent,
                                   const QString &title,
                                   const QVector<GitService::FileStatus> &files) {
        if (files.isEmpty()) {
            return;
        }
        auto *catItem = new QTreeWidgetItem(parent, QStringList{title, QString()});
        catItem->setData(PathColumn, KindRole, QStringLiteral("category"));
        catItem->setExpanded(true);
        for (const GitService::FileStatus &status : files) {
            const QString fileName = QFileInfo(status.path).fileName();
            auto *fileItem = new QTreeWidgetItem(catItem,
                                                  QStringList{fileName, describeStatus(status)});
            fileItem->setData(PathColumn, FullPathRole, status.path);
            fileItem->setData(PathColumn, KindRole, QStringLiteral("file"));
            // 状态颜色
            if (status.xStatus == QLatin1Char('?') && status.yStatus == QLatin1Char('?')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkGreen));
            } else if (status.xStatus == QLatin1Char('M') || status.yStatus == QLatin1Char('M')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkRed));
            } else if (status.xStatus == QLatin1Char('A') || status.yStatus == QLatin1Char('A')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkCyan));
            } else if (status.xStatus == QLatin1Char('D') || status.yStatus == QLatin1Char('D')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::gray));
            }
        }
    };

    // 根目录下的其他文件（如 .pro）
    if (!rootFiles.isEmpty()) {
        for (const GitService::FileStatus &status : rootFiles) {
            const QString fileName = QFileInfo(status.path).fileName();
            auto *fileItem = new QTreeWidgetItem(rootItem,
                                                  QStringList{fileName, describeStatus(status)});
            fileItem->setData(PathColumn, FullPathRole, status.path);
            fileItem->setData(PathColumn, KindRole, QStringLiteral("file"));
            if (status.xStatus == QLatin1Char('?') && status.yStatus == QLatin1Char('?')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkGreen));
            } else if (status.xStatus == QLatin1Char('M') || status.yStatus == QLatin1Char('M')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkRed));
            } else if (status.xStatus == QLatin1Char('A') || status.yStatus == QLatin1Char('A')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::darkCyan));
            } else if (status.xStatus == QLatin1Char('D') || status.yStatus == QLatin1Char('D')) {
                fileItem->setForeground(PathColumn, QBrush(Qt::gray));
            }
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

    m_operationLabel->setText(QStringLiteral("状态：%1").arg(m_operationState));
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
    refreshStatusBar(QStringLiteral("已打开仓库"));
}

void MainWindow::initRepository()
{
    if (!GitService::isGitAvailable()) {
        QMessageBox::warning(this,
                             QStringLiteral("未检测到 Git"),
                             QStringLiteral("请先安装 Git，再执行初始化仓库。"));
        refreshStatusBar(QStringLiteral("初始化失败：未检测到 Git"));
        return;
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
        QMessageBox::warning(this,
                             QStringLiteral("未检测到 Git"),
                             QStringLiteral("检测不到本机的 Git 命令，请先安装 Git。"));
        refreshStatusBar(QStringLiteral("刷新失败：未检测到 Git"));
        refreshFileTree();
        return;
    }

    // 先把工作区所有变更（新增/修改/删除）纳入暂存区，再读取最新状态。
    // 这样文件状态中能准确反映当前仓库中所有\u201c已暂存\u201d或\u201c未跟踪\u201d的文件。
    const GitService::Result addResult = GitService::addAll(m_currentRepoPath);
    if (!addResult.success) {
        refreshStatusBar(QStringLiteral("git add . 失败：%1").arg(addResult.standardError));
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

    QMenu menu(this);
    QAction *actionInfo = menu.addAction(QStringLiteral("查看文件状态"));
    const QPoint globalPos = ui->treeFiles->viewport()->mapToGlobal(pos);
    if (menu.exec(globalPos) == actionInfo) {
        const QString path = item->data(PathColumn, FullPathRole).toString();
        QMessageBox::information(this,
                                 QStringLiteral("文件状态"),
                                 QStringLiteral("%1\n状态：%2").arg(path, item->text(StatusColumn)));
    }
}

void MainWindow::onCloseDiffView()
{
    if (ui->stackedRightPanel != nullptr) {
        ui->stackedRightPanel->setCurrentWidget(ui->pageHistoryView);
    }
    if (ui->labelPreviewFileName != nullptr) {
        ui->labelPreviewFileName->clear();
    }
    if (ui->textDiffView != nullptr) {
        ui->textDiffView->clear();
    }
}

void MainWindow::showFileDiff(const QString &filePath)
{
    if (m_currentRepoPath.isEmpty()) {
        return;
    }
    if (ui->stackedRightPanel == nullptr || ui->textDiffView == nullptr
        || ui->labelPreviewFileName == nullptr) {
        return;
    }

    // 切换到 Diff 视图
    ui->stackedRightPanel->setCurrentWidget(ui->pageFilePreview);
    ui->labelPreviewFileName->setText(filePath);

    // 严格遵循 git diff 行为：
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
        // 严格遵循 git diff：无变更时不显示原文，只给出空提示
        ui->textDiffView->setHtml(
            QStringLiteral("<div style='color:#999;padding:40px;text-align:center;font-size:13px;'>该文件无变更</div>"));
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
    QStringList lines = diffText.split(QLatin1Char('\n'));
    QString html;
    html += QStringLiteral(
        "<pre style='margin:0;font-family:Consolas,Courier New,monospace;font-size:13px;line-height:1.6;'>");

    for (const QString &line : lines) {
        QString escaped = line.toHtmlEscaped();
        QString colorStyle;

        if (line.startsWith(QLatin1String("diff --git"))) {
            colorStyle = QStringLiteral("color:#586069;background:#f6f8fa;font-weight:600;");
        } else if (line.startsWith(QLatin1String("index "))
                   || line.startsWith(QLatin1String("--- "))
                   || line.startsWith(QLatin1String("+++ "))) {
            colorStyle = QStringLiteral("color:#586069;background:#f6f8fa;");
        } else if (line.startsWith(QLatin1String("@@"))) {
            colorStyle = QStringLiteral("color:#6f42c1;background:#f8f5ff;");
        } else if (line.startsWith(QLatin1Char('+')) && !line.startsWith(QLatin1String("+++"))) {
            colorStyle = QStringLiteral("color:#22863a;background:#e6ffed;");
        } else if (line.startsWith(QLatin1Char('-')) && !line.startsWith(QLatin1String("---"))) {
            colorStyle = QStringLiteral("color:#b31d28;background:#ffeef0;");
        } else {
            colorStyle = QStringLiteral("color:#24292e;background:#ffffff;");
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
        m_currentRepoPath, &commits, 50, &errorHint);

    if (!result.success) {
        QTreeWidgetItem *item = new QTreeWidgetItem(
            ui->treeHistory,
            QStringList{QStringLiteral("加载提交历史失败")});
        item->setForeground(0, QBrush(QColor(QStringLiteral("#999"))));
        return;
    }

    if (commits.isEmpty()) {
        QTreeWidgetItem *item = new QTreeWidgetItem(
            ui->treeHistory,
            QStringList{QStringLiteral("暂无提交记录")});
        item->setForeground(0, QBrush(QColor(QStringLiteral("#999"))));
        return;
    }

    for (const auto &commit : commits) {
        QString displayText = QStringLiteral("%1  %2\n    %3  %4")
                                  .arg(commit.shortHash,
                                       commit.message,
                                       commit.author,
                                       commit.date);
        QTreeWidgetItem *item = new QTreeWidgetItem(
            ui->treeHistory, QStringList{displayText});
        item->setData(0, Qt::UserRole, commit.hash);
        item->setToolTip(0, commit.fullMessage);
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
