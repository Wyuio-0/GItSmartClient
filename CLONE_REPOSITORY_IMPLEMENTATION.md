# 克隆仓库功能实现说明

本功能让「克隆仓库」对话框执行真实的 `git clone` 命令：输入远程仓库 URL 与本地存放目录，点击「克隆」后程序会调用系统中的 `git` 可执行文件，完成克隆后自动进入仓库状态；失败时给出详细的错误信息。

---

## 0. 目标行为

1. 用户通过菜单「文件 → 克隆仓库」或欢迎页「克隆远程仓库」按钮打开克隆对话框；
2. 用户填写 `远程仓库 URL` 与 `本地存放目录`，可使用「浏览…」选择已有目录；
3. 对话框点击「克隆」后依次做：
   - 校验 URL 与目录都不为空；
   - 校验本机已安装 `git` 命令；
   - 校验目标目录不存在或为空（避免 `git clone` 报 `already exists` 错误）；
   - 调用 `git clone <url> <target>`；
4. 成功 → 弹出提示框并调用 `accept()` 关闭对话框，主窗口自动进入仓库状态；
5. 失败 → 在对话框中通过 `labelProgress` 显示错误，并弹出 `QMessageBox::warning` 详细列出 `git` 输出的错误信息，此时不关闭对话框，用户可修正后重新尝试；
6. 点击「取消」或关闭对话框 → 视为取消。

---

## 1. 涉及文件

| 文件 | 改动 |
|------|------|
| `clone_dialog.h` | 新增 `repositoryUrl()` / `errorMessage()` 访问器；新增 `onBrowseClicked()` / `onCloneClicked()` 私有槽；新增 `m_errorMessage` 成员； |
| `clone_dialog.cpp` | 改为使用真实 `GitService::runGitCommand` 执行 `git clone`，添加参数校验、目录校验、进度提示、错误反馈； |
| `clone_dialog.ui` | 为本地路径添加水平布局（输入框 + 「浏览…」按钮），URL placeholder 更合理，`labelProgress` 启用 wordWrap； |
| `mainwindow.cpp` | `cloneRepositoryPrototype`：保持原有流程，仅在克隆成功后根据 `localPath()` 刷新状态栏并进入仓库状态，不再使用 demo 目录回退； |
| `gitservice.h` / `gitservice.cpp` | 复用，无需改动；已提供 `isGitAvailable()` / `runGitCommand()` 基础能力； |

---

## 2. 实现要点

### 2.1 为何调用 `git clone <url> <target>` 而不传入工作目录

`git clone` 的目标目录需要不存在或为空；命令签名就是 `git clone <url> [<directory>]`。`GitService::runGitCommand` 的第一个参数是“工作目录”，对 `git clone` 不需要特别指定（用 `QString()` 即可），由 `git clone` 的最后一个参数指定新仓库位置即可。

```cpp
GitService service;
const GitService::Result result = service.runGitCommand(
    QString(),
    QStringList{
        QStringLiteral("clone"),
        url,
        target
    });
```

### 2.2 目录合法性检查

- `targetInfo.exists() && !targetInfo.isDir()` → 目标已存在但不是目录，直接报错；
- `targetInfo.exists() && targetInfo.isDir()` → 用 `QDir(target).entryList(...)` 判断目录是否非空；非空时报错并拒绝，避免 git 输出过于冗长。

### 2.3 避免 UI 假死

执行 `git clone` 时可能会耗时几秒（取决于网络和仓库大小），在调用前：

```cpp
ui->buttonClone->setEnabled(false);
ui->buttonCancel->setEnabled(false);
ui->labelProgress->setText(QStringLiteral("正在克隆 %1 …").arg(url));
QCoreApplication::processEvents();
```

`processEvents()` 让 Qt 立即绘制新状态（按钮灰掉、进度文字变化），避免在 `git clone` 期间界面看起来“卡了”。

> 注：当前为同步调用。若克隆的仓库较大（数百 MB 以上），仍会阻塞主线程；如需更流畅体验，可后续改为在独立线程内运行并通过信号/槽与 UI 通信。

### 2.4 成功与失败的输出判断

`GitService::Result.success == true` → 调用 `QDialog::accept()`，由 `MainWindow` 端接收 `QDialog::Accepted` 并进入仓库状态。

失败时读取 `result.standardError` 优先，其次 `standardOutput`；两者都为空时，给出兜底提示「git clone 执行失败，但未返回错误信息。」

### 2.5 CloneDialog 对外暴露的结果 API

```cpp
QString localPath() const;     // 本地目录（供主窗口进入仓库状态使用）
QString repositoryUrl() const; // 远程 URL（目前仅在错误提示显示，未来可复用）
QString errorMessage() const;  // 失败时的错误信息（供主窗口读取提示）
```

### 2.6 浏览按钮

通过 `QFileDialog::getExistingDirectory(this, "选择本地目录", QString())` 弹出目录选择器，并将选择结果写入 `editLocalPath`，不做强制要求，用户也可手动输入路径。

---

## 3. 核心代码（clone_dialog.cpp）

```cpp
#include "clone_dialog.h"
#include "ui_clone_dialog.h"

#include "gitservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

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
    const QString directory = QFileDialog::getExistingDirectory(
        this,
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
    const GitService::Result result = service.runGitCommand(
        QString(),
        QStringList{
            QStringLiteral("clone"),
            url,
            target
        });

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
```

---

## 4. 主窗口（mainwindow.cpp）的对接

`cloneRepositoryPrototype` 保持最小改动：只把「本地目录为空时 return」的提示文案调整为更合理的表达，并在克隆成功后刷新状态栏、调用 `switchToRepositoryState()` 进入仓库状态。

```cpp
void MainWindow::cloneRepositoryPrototype()
{
    CloneDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        refreshStatusBar(QStringLiteral("已取消克隆仓库"));
        return;
    }

    const QString repoPath = dialog.localPath().trimmed();
    if (repoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("克隆成功但本地路径为空，未进入仓库"));
        return;
    }

    refreshStatusBar(QStringLiteral("克隆完成：%1").arg(repoPath));
    switchToRepositoryState(repoPath, QStringLiteral("main"));
}
```

由于 `CloneDialog::accept()` 仅在真正克隆成功后被调用，因此这里不需要再次检查 `.git` 目录；`switchToRepositoryState` 内部也不依赖 `.git`，不会产生新错误。

---

## 5. 验证方式

1. 启动程序；
2. 点击「文件 → 克隆仓库」或欢迎页「克隆远程仓库」；
3. 留空 URL 或目录 → 应弹出「参数不完整」警告；
4. 输入一个不可写的路径（如 `C:/Windows`） → `git clone` 会失败，对话框内会显示来自 git 的真实错误文字；
5. 选择一个有效公开仓库（如 `https://github.com/octocat/Hello-World.git`）+ 新建的空目录 → 应在几秒内完成克隆，并自动进入仓库状态；
6. 使用同一个目录再点击「克隆」→ 应被「目标目录不为空」校验拦截，不会重复克隆。

---

## 6. 已知限制与未来可扩展点

- **同步执行**：`git clone` 在主线程执行，大仓库会造成短暂卡顿；可后续改用 `QProcess` 异步模式 + `finished` 信号，或 `QThread` + `QtConcurrent::run` 以实现后台克隆；
- **凭证/SSH**：如果目标是私有仓库，SSH key 或 HTTPS 用户名/密码需要由系统凭据管理器提供；程序不会弹出额外的凭据输入框；若仓库需要凭证，需提前在 Git 中配置；
- **进度条**：当前仅在 `labelProgress` 中展示文字（「正在克隆 …」/「克隆完成」/「克隆失败」），未来可读取 `git clone --progress` 输出解析百分比，改成真实进度条；
- **可选 `--depth 1`**：可在 UI 中添加「浅克隆（快速）」复选框，对应 `git clone --depth 1`；
- **URL 校验**：目前仅做非空校验；可补充对 `http://` / `https://` / `git@` 等典型协议的检查，避免用户误输入错误格式；
- **克隆到不存在目录**：`git clone` 默认会在父目录存在时自动创建末级目录。本实现未强制要求父目录存在，因为 `git` 本身会给出清晰错误。

以上即本次「克隆仓库」功能的实现与说明。克隆成功后由主窗口直接进入仓库状态，保持与其他入口一致的用户体验；失败时所有错误信息来自 git 自身，便于定位问题。
