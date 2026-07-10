# Tasks

- [x] Task 1: 在 GitService 中添加 `listTrackedFiles` 方法
  - [x] 在 `gitservice.h` 中声明 `listTrackedFiles(repoPath, files, errorHint)`
  - [x] 在 `gitservice.cpp` 中实现：调用 `git ls-files` 解析每行文件路径，无状态文件 xStatus/yStatus 设为 `' '`（空格，表示无变更）

- [x] Task 2: 修改 `MainWindow::onRefreshFileStatus` 合并两个数据源
  - [x] 在 `readFileStatus` 读取变更文件后，额外调用 `listTrackedFiles` 获取全部已跟踪文件
  - [x] 将 `listTrackedFiles` 结果中不在 `m_cachedStatus` 里的文件追加进去（即无变更的已跟踪文件）
  - [x] 无变更文件在 `FileStatus` 中 xStatus=' ', yStatus=' '

- [x] Task 3: 修改 `MainWindow::refreshFileTree` 处理无变更文件
  - [x] 无变更文件（xStatus=' ' 且 yStatus=' '）在文件树中显示为「无变更」状态文字
  - [x] 无变更文件使用默认/黑色前景色
  - [x] 未跟踪文件（`??`）仍使用绿色

- [x] Task 4: 调整「只看变更文件」过滤器行为
  - [x] 勾选「只看变更文件」时，过滤掉无变更的已跟踪文件（xStatus=' ' 且 yStatus=' '）
  - [x] 未勾选时显示全部文件

- [x] Task 5: 调整底部统计与状态栏
  - [x] 「N 个文件未提交」仅统计有变更的文件（排除无变更和忽略文件）
  - [x] 状态栏 `↑M ↓U` 统计保持原有逻辑

- [x] Task 6: 生成 BUGFIX_FILE_TREE_ALL_FILES.md 文档

# Task Dependencies
- Task 2 依赖 Task 1
- Task 3 依赖 Task 2
- Task 4 依赖 Task 3
- Task 5 依赖 Task 3
- Task 6 无依赖（可并行）