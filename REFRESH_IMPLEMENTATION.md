# 刷新功能实现说明

本功能在「文件目录」区域底部新增「刷新」按钮，并在应用焦点回到主窗口时，自动执行一次刷新流程：先在当前仓库根执行 `git add .` 把所有工作区变更纳入暂存区，再通过 `git status --porcelain=v1` 重绘左侧文件树与状态栏。刷新完全基于事件驱动，不使用任何轮询/定时器重复触发。

---

## 1. 目标行为

1. **手动刷新**：点击左侧「文件目录」底部的「刷新」按钮，立即触发刷新；
2. **自动刷新**：当系统焦点从别的窗口（例如 IDE、文件管理器）切回本应用的主窗口时，自动触发一次刷新；
3. **刷新内容**：
   - 先在当前仓库目录执行 `git add .`，把新增/修改/删除等工作区变更全部暂存；
   - 调用 `git status --porcelain=v1` 获取最新文件状态；
   - 重建左侧文件树（目录/文件节点、颜色、状态列）；
   - 更新底部「N 个文件未提交」与状态栏的 `↑M ↓U` 概览。
4. **无轮询**：不设置任何周期触发的定时器；仅由用户点击或应用焦点变化事件触发；
5. **防抖**：短时间内连续的焦点变化会合并为一次刷新（300 ms 窗口），避免不必要的重复调用；
6. **空仓库防护**：未打开仓库时不会执行任何 git 命令，只在状态栏给出提示。

其他功能（打开/初始化/克隆仓库、分支、推送等）保持原有行为不变。

---

## 2. 涉及文件与改动

| 文件 | 主要改动 |
|------|---------|
| `gitservice.h` | 新增 `GitService::addAll(const QString &repoPath)` 静态方法声明； |
| `gitservice.cpp` | 新增 `GitService::addAll`：在指定工作目录执行 `git add .`；空路径直接返回失败； |
| `mainwindow.h` | 新增 `onApplicationFocusChanged(QWindow *)` 私有槽；新增 `m_debounceTimer` 成员； |
| `mainwindow.cpp` | 构造函数中创建 `m_debounceTimer`（`setSingleShot(true)`、间隔 300 ms）；在 `setupConnections` 中连接 `QGuiApplication::focusWindowChanged` 与防抖计时器；`onRefreshFileStatus` 改为先调用 `GitService::addAll` 再读取文件状态；新增 `onApplicationFocusChanged` 用于焦点回来时触发一次刷新； |

---

## 3. 关键实现细节

### 3.1 `GitService::addAll`

```cpp
GitService::Result GitService::addAll(const QString &repoPath)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库，无法执行 git add .");
        return result;
    }
    return runGitCommand(repoPath, QStringList{QStringLiteral("add"), QStringLiteral(".")});
}
```

- 直接调用现有统一入口 `runGitCommand`，无需自行处理路径与环境变量；
- `git add .` 语义：把当前工作目录下（相对于仓库根）所有新增、修改、删除的变更全部暂存；
- 如果目录为空，直接返回失败结果，不触发 git 命令。

### 3.2 `MainWindow::onRefreshFileStatus` 新流程

```cpp
void MainWindow::onRefreshFileStatus()
{
    m_cachedStatus.clear();
    if (m_currentRepoPath.isEmpty()) {
        refreshFileTree();
        refreshStatusBar(QStringLiteral("未打开仓库"));
        return;
    }
    if (!GitService::isGitAvailable()) {
        QMessageBox::warning(...);
        refreshStatusBar(QStringLiteral("刷新失败：未检测到 Git"));
        refreshFileTree();
        return;
    }

    // 1) 把工作区全部变更暂存
    const GitService::Result addResult = GitService::addAll(m_currentRepoPath);
    if (!addResult.success) {
        refreshStatusBar(QStringLiteral("git add . 失败：%1").arg(addResult.standardError));
    }

    // 2) 读取最新状态并重绘文件树
    QString errorHint;
    const GitService::Result result = GitService::readFileStatus(m_currentRepoPath,
                                                                  &m_cachedStatus,
                                                                  &errorHint);
    if (!result.success) {
        refreshStatusBar(QStringLiteral("刷新失败：%1").arg(errorHint));
    } else {
        refreshStatusBar(QStringLiteral("已刷新文件状态：%1")
                             .arg(summarizeAggregatedStatus(m_cachedStatus)));
    }
    refreshFileTree();
}
```

- **先 add 再 status**：用户修改外部文件后，`git status` 能准确反映出：
  - 新增但未跟踪的文件（`??`）；
  - 已暂存的修改/新增/删除（`X ` 列）；
  - 工作树后续变化（` Y` 列）；
- 同时在 UI 中提供对「刷新失败」的清晰提示。

### 3.3 事件驱动的自动刷新：`QGuiApplication::focusWindowChanged`

```cpp
connect(QGuiApplication::instance(),
        &QGuiApplication::focusWindowChanged,
        this,
        &MainWindow::onApplicationFocusChanged);
```

- 这是 Qt 提供的全局焦点变化事件信号：每当有新的 `QWindow` 获得焦点时触发；
- 我们在槽函数中：
  1. 若 `focusWindow == nullptr`，认为应用失去焦点，不做处理；
  2. 若 `focusWindow != windowHandle()`，即焦点落在其他窗口（子窗口 / 弹窗 / 其他应用），不刷新；
  3. 若落在本主窗口，且当前已打开仓库，触发一次刷新。

### 3.4 防抖计时器 `m_debounceTimer`

```cpp
m_debounceTimer = new QTimer(this);
m_debounceTimer->setSingleShot(true);
m_debounceTimer->setInterval(300);
connect(m_debounceTimer, &QTimer::timeout, this, &MainWindow::onRefreshFileStatus);
```

- `setSingleShot(true)`：**只会在启动后触发一次**，之后自动停止；与轮询（`start()` 后周期性重复）完全不同；
- 在收到焦点变化事件后，我们不直接调用 `onRefreshFileStatus`，而是调用 `m_debounceTimer->start()`；
- 如果在 300 ms 内再次收到焦点变化事件（用户可能在多个窗口间来回切换），`start()` 会重置倒计时，从而把多次事件合并成一次刷新；
- 当 300 ms 窗口内没有新的事件，`timeout` 才真正执行 `onRefreshFileStatus`，只执行一次。

### 3.5 为何不使用 `QFileSystemWatcher`

- 也考虑过 `QFileSystemWatcher` 监听 `.git/` 下的 `index`、`HEAD` 等文件变化；
- 但它在 Windows 大量子目录下会占用不少句柄，且 `.git` 内部文件更新节奏与工作区并不一一对应；
- 本需求强调「焦点回来时刷新一次」，因此选择更直观的 `focusWindowChanged`，实现简单、行为可预测。

### 3.6 未打开仓库时的保护

- `m_currentRepoPath.isEmpty()` 时，`onRefreshFileStatus` 直接更新状态为「未打开仓库」，跳过所有 git 命令；
- 同样地，`onApplicationFocusChanged` 中若未打开仓库就不触发刷新，避免无效调用。

---

## 4. 验证方式

1. 打开应用，点击「文件 → 打开仓库」选择一个已有的 Git 仓库；
2. 使用外部编辑器（VS Code / Notepad / 文件管理器）在仓库中新增或修改一个文件；
3. 保持外部窗口处于前台，观察本应用：**不要发生任何刷新**（验证无轮询）；
4. 用鼠标点回本应用主窗口：**状态栏应在 300 ms 后更新为新的「已刷新文件状态 ...」**，左侧文件树应出现该文件；
5. 在应用主窗口内用 `Alt+Tab` / 鼠标快速切换几个子窗口再切回主窗口：**应只触发一次刷新**（验证防抖）；
6. 点击左侧底部「刷新」按钮：**立即刷新**，行为与自动刷新一致。

---

## 5. 可复用到未来 Git 操作的经验

- **事件驱动优于轮询**：任何需要“感知外部变化”的功能，优先考虑 Qt 提供的事件或信号（焦点变化、窗口激活、文件系统事件），而不是启动 `QTimer` 做周期轮询；
- **SingleShot + Start** 组合既是防抖也是节流：在用户高频操作场景下非常通用；
- **把真正的 Git 命令封装到 `GitService`**：所有 git 操作都通过 `runGitCommand`/专用静态方法暴露给 UI，避免在 `mainwindow.cpp` 中拼写 git 参数；
- **先变更再状态的模式**：`git add` / `git reset` / `git commit` 后，统一调用 `readFileStatus` + `refreshFileTree` + `refreshStatusBar`，可复用为几乎所有基于 git 的操作后刷新流程。

以上是本次「刷新功能」的实现说明。
