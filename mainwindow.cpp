#include "mainwindow.h"

#include "ai_settings_dialog.h"
#include "branch_dialog.h"
#include "clone_dialog.h"
#include "gitservice.h"
#include "help_dialog.h"
#include "preferences_dialog.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QBrush>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QPushButton>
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
        refreshStatusBar(QStringLiteral("Push 功能暂未接入"));
    });
    connect(ui->actionFetch, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("Fetch 功能暂未接入"));
    });
    connect(m_remoteAction, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("远端管理功能暂未接入"));
    });
    connect(ui->actionPull, &QAction::triggered, this, [this]() {
        refreshStatusBar(QStringLiteral("Pull 功能暂未接入"));
    });
    connect(ui->actionAiSettings, &QAction::triggered, this, [this]() {
        AiSettingsDialog dialog(this);
        dialog.exec();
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
    connect(ui->buttonOpenRepoWelcome, &QPushButton::clicked, this, &MainWindow::openRepositoryPrototype);
    connect(ui->buttonInitRepoWelcome, &QPushButton::clicked, this, &MainWindow::initRepository);
    connect(ui->buttonCloneRepoWelcome, &QPushButton::clicked, this, &MainWindow::cloneRepositoryPrototype);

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
    // 用 X/Y 的字符表达：X 表示暂存区变更，Y 表示工作树变更。
    // 参考 `git status --porcelain=v1`： M 修改、A 新增、D 删除、R 重命名、
    // C 复制、?? 未跟踪、!! 忽略、UU 未合并等。
    QString xStr = status.xStatus.isSpace() ? QStringLiteral(" ") : QString(status.xStatus);
    QString yStr = status.yStatus.isSpace() ? QStringLiteral(" ") : QString(status.yStatus);
    return QStringLiteral("%1%2").arg(xStr, yStr);
}

QString MainWindow::summarizeAggregatedStatus(const QVector<GitService::FileStatus> &statuses) const
{
    if (statuses.isEmpty()) {
        return QStringLiteral("无变更");
    }
    int modified = 0;
    int untracked = 0;
    int added = 0;
    int deleted = 0;
    int renamed = 0;
    int conflict = 0;

    for (const GitService::FileStatus &s : statuses) {
        const QChar x = s.xStatus.toUpper();
        const QChar y = s.yStatus.toUpper();
        if (x == QLatin1Char('?') && y == QLatin1Char('?')) {
            ++untracked;
            continue;
        }
        if (x == QLatin1Char('!') && y == QLatin1Char('!')) {
            // 被忽略的文件不计入未提交计数。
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

    // 以“目录/文件”树结构组织条目：路径按 "/" 切分，按字典序排序并合并。
    QMap<QString, QTreeWidgetItem *> dirMap;
    QVector<GitService::FileStatus> matching;
    matching.reserve(m_cachedStatus.size());

    int totalChanged = 0;
    auto isIgnored = [](const GitService::FileStatus &s) {
        return s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!');
    };
    auto isRealTracked = [&isIgnored](const GitService::FileStatus &s) {
        return !isIgnored(s);
    };

    for (const GitService::FileStatus &status : m_cachedStatus) {
        if (isIgnored(status)) {
            continue;
        }
        ++totalChanged;
        if (!keyword.isEmpty() && !status.path.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        matching.append(status);
    }

    if (changedOnly && matching.isEmpty() && totalChanged == 0) {
        auto *hint = new QTreeWidgetItem(QStringList{QStringLiteral("（当前没有变更文件）"), QString()});
        hint->setFlags(hint->flags() & ~Qt::ItemIsSelectable);
        ui->treeFiles->addTopLevelItem(hint);
    }

    // 为每条匹配路径建立树节点。
    for (const GitService::FileStatus &status : matching) {
        const QString path = status.path;
        QStringList segments = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (segments.isEmpty()) {
            continue;
        }

        QTreeWidgetItem *parent = nullptr;
        QString prefix;
        for (int i = 0; i < segments.size() - 1; ++i) {
            if (prefix.isEmpty()) {
                prefix = segments.at(i);
            } else {
                prefix += QStringLiteral("/") + segments.at(i);
            }
            QTreeWidgetItem *dirItem = dirMap.value(prefix, nullptr);
            if (dirItem == nullptr) {
                if (parent == nullptr) {
                    dirItem = new QTreeWidgetItem(QStringList{segments.at(i), QString()});
                    ui->treeFiles->addTopLevelItem(dirItem);
                } else {
                    dirItem = new QTreeWidgetItem(parent, QStringList{segments.at(i), QString()});
                }
                dirItem->setData(PathColumn, FullPathRole, prefix);
                dirItem->setData(PathColumn, KindRole, QStringLiteral("dir"));
                dirItem->setForeground(PathColumn, QBrush(Qt::darkBlue));
                dirMap.insert(prefix, dirItem);
            }
            parent = dirItem;
        }

        const QString &fileName = segments.last();
        auto *fileItem = new QTreeWidgetItem(QStringList{fileName, describeStatus(status)});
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
        if (parent == nullptr) {
            ui->treeFiles->addTopLevelItem(fileItem);
        } else {
            parent->addChild(fileItem);
        }
    }

    // 折叠/展开控制：顶层自动展开。
    for (int i = 0; i < ui->treeFiles->topLevelItemCount(); ++i) {
        ui->treeFiles->expandItem(ui->treeFiles->topLevelItem(i));
    }

    ui->labelUncommittedCount->setText(QStringLiteral("%1 个文件未提交").arg(totalChanged));
}

void MainWindow::refreshStatusBar(const QString &operationState)
{
    if (!operationState.isNull()) {
        m_operationState = operationState;
    }

    m_repoLabel->setText(m_currentRepoPath.isEmpty()
                             ? QStringLiteral("仓库：未打开仓库")
                             : QStringLiteral("仓库：%1").arg(m_currentRepoPath));

    int changed = 0;
    int untracked = 0;
    for (const GitService::FileStatus &s : m_cachedStatus) {
        if (s.xStatus == QLatin1Char('!') && s.yStatus == QLatin1Char('!')) {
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
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(false);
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
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(false);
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
    ui->stackedMain->setCurrentWidget(ui->pageWorkspace);
    ui->frameCommitBar->setVisible(false);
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
    // 这样文件状态中能准确反映当前仓库中所有“已暂存”或“未跟踪”的文件。
    const GitService::Result addResult = GitService::addAll(m_currentRepoPath);
    if (!addResult.success) {
        refreshStatusBar(QStringLiteral("git add . 失败：%1").arg(addResult.standardError));
    }

    QString errorHint;
    const GitService::Result result = GitService::readFileStatus(m_currentRepoPath,
                                                                  &m_cachedStatus,
                                                                  &errorHint);
    if (!result.success) {
        QString message = errorHint.isEmpty() ? result.toString() : errorHint;
        refreshStatusBar(QStringLiteral("刷新失败：%1").arg(message));
    } else {
        refreshStatusBar(QStringLiteral("已刷新文件状态：%1").arg(summarizeAggregatedStatus(m_cachedStatus)));
    }

    refreshFileTree();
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
