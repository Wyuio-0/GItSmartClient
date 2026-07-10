# 文件树展示所有仓库文件 Bug 修复

修复左侧文件树仅显示 `git status` 有变更文件而不显示无变更已跟踪文件的问题。

---

## 问题描述

此前 `MainWindow::onRefreshFileStatus` 仅调用 `GitService::readFileStatus`（底层为 `git status --porcelain`），该命令只输出有状态变更的文件（修改/新增/未跟踪/删除等）。已跟踪但未变更的文件从不显示，导致用户无法浏览完整仓库目录结构。

## 修复方案

在刷新流程中新增 `git ls-files` 调用，获取所有已跟踪文件，与 `git status --porcelain` 结果合并后展示。

### 数据流

```
git status --porcelain  →  有变更文件（含状态码）
git ls-files            →  所有已跟踪文件（无状态码）
         ↓
    合并去重（用 QSet）
         ↓
  m_cachedStatus（完整文件列表）
         ↓
  refreshFileTree（树形展示）
```

---

## 涉及文件

| 文件 | 改动 |
|------|------|
| `gitservice.h` | 新增 `listTrackedFiles(repoPath, files, errorHint)` 声明 |
| `gitservice.cpp` | 新增 `listTrackedFiles` 实现：调用 `git ls-files`，每行解析为 `FileStatus{path, ' ', ' '}` |
| `mainwindow.cpp` | 三处修改：`onRefreshFileStatus` 合并两数据源；`refreshFileTree` 处理无变更文件显示与过滤；`describeStatus`/`summarizeAggregatedStatus`/`refreshStatusBar` 排除无变更文件 |

---

## 关键实现

### 1. `GitService::listTrackedFiles`

```cpp
GitService::Result GitService::listTrackedFiles(const QString &repoPath,
                                                  QVector<FileStatus> *files,
                                                  QString *errorHint)
{
    // 调用 git ls-files
    Result result = runGitCommand(repoPath, QStringList{QStringLiteral("ls-files")});
    // 解析每行 → FileStatus{path, ' ', ' '}
}
```

### 2. `onRefreshFileStatus` 合并

```cpp
// 先读取有变更文件
GitService::readFileStatus(m_currentRepoPath, &m_cachedStatus, &errorHint);

// 再读取所有已跟踪文件，合并无变更的
QVector<GitService::FileStatus> trackedFiles;
GitService::listTrackedFiles(m_currentRepoPath, &trackedFiles);
QSet<QString> existingPaths;
for (const auto &s : m_cachedStatus) existingPaths.insert(s.path);
for (const auto &tf : trackedFiles) {
    if (!existingPaths.contains(tf.path)) m_cachedStatus.append(tf);
}
```

### 3. `refreshFileTree` 无变更文件处理

- 无变更文件（`xStatus.isSpace() && yStatus.isSpace()`）状态列显示「无变更」
- 无变更文件使用默认前景色（不设置特殊颜色）
- 「只看变更文件」勾选时过滤掉无变更文件

### 4. 统计调整

- 「N 个文件未提交」：仅统计 `!isUnmodified` 且 `!isIgnored` 的文件
- 状态栏 `↑M ↓U`：排除无变更文件
- `summarizeAggregatedStatus`：排除无变更文件

---

## 验证方式

1. 打开一个已有提交记录的仓库 → 文件树应显示所有已跟踪文件
2. 无变更文件状态列显示「无变更」，使用默认黑色
3. 有变更文件（修改/新增/未跟踪等）状态列显示对应状态码，颜色不变
4. 勾选「只看变更文件」→ 无变更文件被过滤
5. 取消勾选 → 全部文件恢复显示
6. 「N 个文件未提交」仅统计有变更文件数
7. 空仓库（刚 `git init` 无文件）→ 显示「（当前没有文件）」