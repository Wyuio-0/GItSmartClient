# 打开仓库操作实现说明

本文档记录本 Qt 项目「打开仓库」功能的具体实现步骤与行为要求：**只有选中目录下存在 `.git` 时才允许打开仓库，其他情况一律弹窗提示用户**。该功能仅修改主窗口的「打开仓库」入口（`openRepositoryPrototype`），不改动其他任何功能。

---

## 0. 目标行为

1. 用户通过菜单「文件 → 打开仓库」或欢迎页「打开本地仓库」按钮触发同一函数 `MainWindow::openRepositoryPrototype`；
2. 通过 `QFileDialog::getExistingDirectory` 选择一个本地目录；
3. 若点击「取消」→ 关闭对话框 → 直接返回并在状态栏提示「已取消打开仓库」；
4. 若目录下存在 `.git` → 进入仓库状态（调用 `switchToRepositoryState`）；
5. 其他所有情况（目录不存在 `.git`、权限导致无法判定、空目录等）→ 统一弹出警告对话框并中止打开。

```
选择目录
├─ 用户取消 → return
├─ <目录>/.git 存在 → 进入仓库状态（成功
└─ 其他情况 → QMessageBox::warning 弹窗 + return
```

---

## 1. 涉及文件

| 文件 | 作用 | 是否有修改 |
|------|------|------------|
| `mainwindow.h` | 主窗口类声明（含 `openRepositoryPrototype` 槽声明） | 否 |
| `mainwindow.cpp` | 主窗口实现（修改 `openRepositoryPrototype` 内逻辑 | 是 |
| `mainwindow.ui` | 主窗口 UI / 菜单与欢迎页按钮 | 否 |
| `gitclient.pro` | Qt 构建脚本 | 否 |

---

## 2. 修改要点

### 2.1 使用的 Qt API

**`QFileInfo` + `.exists()` 判断仓库是否存在 `.git`：

```cpp
const QFileInfo gitDotFile(QStringLiteral("%1/.git").arg(repoPath));
if (!gitDotFile.exists()) { ... }
```

- 为什么用 `QFileInfo`：`QFileInfo::exists()` 既能识别普通目录，也能识别 `.git` 指向其他位置的情况（Git worktree 或子模块的 `.git` 文件）；
- 路径拼接使用 `QStringLiteral("%1/.git").arg(repoPath)`，比硬编码更直观，且与平台无关，Qt 内部会自动处理 `/` 与 `\` 。

### 2.2 弹窗提示

```cpp
QMessageBox::warning(this,
                     QStringLiteral("无法打开仓库"),
                     QStringLiteral("%1 不是有效的 Git 仓库（未找到 .git）。\n"
                                    "请选择含有 .git 的目录，或先初始化仓库。")
                         .arg(repoPath));
```

- 使用 `QMessageBox::warning` 提供带警告图标的模态对话框；
- 对话框默认居中显示在主窗口上方；
- 关闭对话框后通过 `refreshStatusBar()` 同步更新状态栏信息，便于调试。

### 2.3 成功分支

```cpp
refreshStatusBar(QStringLiteral("已打开仓库 %1").arg(repoPath));
switchToRepositoryState(repoPath, QStringLiteral("main"));
```

- `refreshStatusBar()` 用于在状态栏显示当前仓库路径；
- `switchToRepositoryState()` 是项目原有的状态切换函数，用于展示仓库工作区、提交信息等；
- 分支名固定传入 `QStringLiteral("main")`（不涉及分支检测的新逻辑）。

---

## 3. 最终代码（`mainwindow.cpp`）

```cpp
void MainWindow::openRepositoryPrototype()
{
    const QString repoPath = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("选择本地仓库目录"),
        QString());
    if (repoPath.isEmpty()) {
        refreshStatusBar(QStringLiteral("已取消打开仓库"));
        return;
    }

    const QFileInfo gitDotFile(QStringLiteral("%1/.git").arg(repoPath));
    if (!gitDotFile.exists()) {
        QMessageBox::warning(
            this,
            QStringLiteral("无法打开仓库"),
            QStringLiteral("%1 不是有效的 Git 仓库（未找到 .git）。\n"
                           "请选择含有 .git 的目录，或先初始化仓库。")
                .arg(repoPath));
        refreshStatusBar(QStringLiteral("打开失败：%1 不是 Git 仓库").arg(repoPath));
        return;
    }

    refreshStatusBar(QStringLiteral("已打开仓库 %1").arg(repoPath));
    switchToRepositoryState(repoPath, QStringLiteral("main"));
}
```

---

## 4. 不做的事情（保持不变的部分）

- 不自动 `git init`；
- 不修改「初始化仓库」功能；
- 不修改欢迎页其他按钮；
- 不修改菜单结构；
- 不改动分支检测 / 远程仓库管理等；
- 不新增 `GitService` 的函数；

本功能仅做 `.git` 存在性判断 + 弹窗或状态切换两类操作。

---

## 5. 验证方式

1. 启动程序；
2. 点击「文件 → 打开仓库」或欢迎页「打开本地仓库」；
3. 选择一个**没有** `.git` 的目录 → 应弹出「无法打开仓库」对话框并中止；
4. 选择一个**已有** `.git` 的仓库（例如项目根目录即可）→ 应成功进入仓库状态；
5. 点击对话框中的「取消」按钮 → 状态栏显示「已取消打开仓库」。

---

## 6. 小结

- 核心逻辑：`.git` 存在性检查 + 分支判定；
- 交互反馈：模态警告弹窗 + 状态栏文字提示；
- 状态切换：复用原有的 `switchToRepositoryState()`，未新增状态机；
- 改动范围：仅 `mainwindow.cpp` 中的一个函数，不扩散到其他模块。
