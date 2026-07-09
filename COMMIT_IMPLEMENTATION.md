# Commit 功能实现说明

本功能在底部提交栏实现 `git commit` 操作：用户在输入框填写提交信息，点击「提交」按钮后执行 `git commit -m <message>`，成功后清空输入框、刷新文件树，并给出成功提示。

---

## 1. 目标行为

1. 打开仓库后，底部 `frameCommitBar` 自动显示（之前始终隐藏）；
2. 用户在 `editCommitMessage` 中填写提交说明；
3. 点击「提交」按钮：
   - 校验仓库已打开 → 否则弹窗提示并中止；
   - 校验提交信息非空 → 否则弹窗提示并中止；
   - 调用 `git commit -m <message>`；
   - 成功 → 清空输入框、刷新文件树、弹窗提示成功、状态栏更新；
   - 失败 → 弹窗显示 git 原始错误信息、状态栏更新；
4. `buttonGenerateMessage`（AI 生成）按钮保持未接入状态，不处理。

其他功能（打开/初始化/克隆仓库、刷新、文件树等）保持原有行为不变。

---

## 2. 涉及文件与改动

| 文件 | 主要改动 |
|------|---------|
| `gitservice.h` | 新增 `commit(repoPath, message)` 静态方法声明； |
| `gitservice.cpp` | 新增 `GitService::commit`：校验 repoPath 与 message 非空后调用 `git commit -m <message>`； |
| `mainwindow.h` | 新增 `onCommit()` 私有槽声明； |
| `mainwindow.cpp` | 在 `setupConnections` 中绑定 `buttonCommit->clicked` 到 `onCommit`；将三个仓库入口（打开/初始化/克隆）中的 `frameCommitBar->setVisible(false)` 改为 `setVisible(true)`；新增 `onCommit()` 实现； |

---

## 3. 关键实现细节

### 3.1 `GitService::commit`

```cpp
GitService::Result GitService::commit(const QString &repoPath, const QString &message)
{
    if (repoPath.isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("当前未打开仓库，无法执行 git commit。");
        return result;
    }
    if (message.trimmed().isEmpty()) {
        Result result;
        result.success = false;
        result.standardError = QStringLiteral("提交信息不能为空。");
        return result;
    }
    return runGitCommand(repoPath,
                         QStringList{QStringLiteral("commit"),
                                     QStringLiteral("-m"),
                                     message});
}
```

- 防御性校验：空仓库路径或空 message 直接返回失败，不调用 git；
- 使用统一入口 `runGitCommand`，参数为 `commit`、`-m`、`message`；
- message 中允许含空格、换行等，由 git 自行处理。

### 3.2 `MainWindow::onCommit` 流程

1. 检查 `m_currentRepoPath` 是否为空 → 弹窗「当前未打开仓库」；
2. 读取 `editCommitMessage->text().trimmed()` → 为空则弹窗「请填写提交说明」；
3. 调用 `GitService::commit(m_currentRepoPath, message)`；
4. 失败 → 弹窗显示 `result.standardError`（git 原始错误），状态栏更新；
5. 成功 → 清空输入框、调用 `onRefreshFileStatus()` 刷新文件树、弹窗提示成功。

```cpp
void MainWindow::onCommit()
{
    if (m_currentRepoPath.isEmpty()) {
        QMessageBox::warning(...);
        return;
    }
    const QString message = ui->editCommitMessage->text().trimmed();
    if (message.isEmpty()) {
        QMessageBox::warning(...);
        return;
    }
    const GitService::Result result = GitService::commit(m_currentRepoPath, message);
    if (!result.success) {
        QMessageBox::warning(...);
        return;
    }
    ui->editCommitMessage->clear();
    onRefreshFileStatus();
    QMessageBox::information(...);
    refreshStatusBar(...);
}
```

### 3.3 commit bar 可见性

之前三个仓库入口（`openRepositoryPrototype`、`initRepository`、`cloneRepositoryPrototype`）都设置 `frameCommitBar->setVisible(false)`。现在改为 `setVisible(true)`，打开仓库后底部提交栏始终可见。

### 3.4 与刷新流程的配合

- 提交成功后调用 `onRefreshFileStatus()`，会先执行 `git add .` 再 `git status`；
- 因为刚 commit 完暂存区已清空，所以刷新后文件树中不再有「已暂存」的文件。

---

## 4. 验证方式

1. 打开任意 Git 仓库 → 底部应出现提交栏；
2. 用外部编辑器新增/修改文件 → 切回应用 → 刷新后文件树显示变更；
3. 不填提交信息直接点击「提交」→ 弹窗提示「请填写提交说明」；
4. 填写提交信息后点击「提交」→ 弹窗提示「已成功提交」，文件树变更清空；
5. 在命令行执行 `git log -1` 确认提交记录存在。

---

## 5. 可复用到未来 Git 操作的经验

- **commit 的通用模式**：`git commit -m "message"` 是标准签名，后续可扩展为 `git commit -a -m`（跳过 add 直接提交全部已跟踪文件）或 `git commit --amend`（修改上一次提交）；
- **UI 操作后统一刷新**：`onCommit` 成功后调用 `onRefreshFileStatus()` 的模式，可复用到 `git reset`、`git stash`、`git merge` 等任何会改变仓库状态的操作；
- **防御性校验前置**：在 `GitService` 层校验参数有效性，在 `MainWindow` 层校验 UI 状态，两层各司其职，避免在 UI 层拼写 git 参数。

以上是本次「Commit」功能的实现说明。