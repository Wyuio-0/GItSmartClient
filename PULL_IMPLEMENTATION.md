# Pull 功能实现文档

## 功能概述

实现工具栏中的 Pull 按钮，支持从远程仓库拉取更新到当前本地分支。

## 涉及文件

- `gitservice.h` / `gitservice.cpp` - GitService 层新增 pullBranch 方法
- `mainwindow.cpp` - Pull 按钮业务逻辑

## 实现细节

### 1. GitService 层

新增静态方法：

- `pullBranch(const QString &repoPath, const QString &remote = QString(), const QString &branch = QString())`
  - 执行 `git pull --no-edit <remote> <branch>`
  - `--no-edit` 参数禁止弹出编辑器，直接使用默认合并提交信息
  - 不传 remote 和 branch 时，使用当前分支的上游跟踪配置
  - 超时时间设置为 120 秒（拉取可能需要较长时间）

### 2. MainWindow 业务逻辑

Pull 按钮（actionPull）触发流程：

1. **仓库检查**：未打开仓库时提示并返回
2. **未完成合并检查**：
   - 检测到存在未完成的合并（MERGE_HEAD 存在）
   - 弹出确认框询问是否中止当前合并
   - 用户选择"是"则执行 `git merge --abort` 并刷新状态
3. **当前分支检查**：不在任何分支上（detached HEAD）时拒绝操作
4. **远端仓库检查**：没有配置远端时提示添加
5. **确定拉取源**：
   - 优先使用当前分支的上游跟踪（upstream）
   - 没有上游时让用户选择远端，默认分支名与本地分支同名
6. **确认对话框**：显示拉取源和目标分支，用户确认后执行
7. **执行 Pull**：调用 `GitService::pullBranch`
8. **结果处理**：
   - **成功**：显示拉取结果信息，刷新文件树和状态栏
   - **冲突**：检测到 "CONFLICT" / "conflict" 关键字时，提示冲突详情，刷新文件状态
   - **本地有未提交改动**：检测到 "would be overwritten by merge" 或 "Your local changes" 时，给出明确提示和建议
   - **其他错误**：显示错误信息

## 使用方式

1. 打开一个 Git 仓库（需已配置远端）
2. 点击工具栏的 **Pull** 按钮
3. 确认拉取源和目标分支
4. 查看拉取结果

## 注意事项

- Pull 操作等价于 `git fetch` + `git merge` 的组合
- 使用 `--no-edit` 参数，不会弹出编辑器
- 产生冲突时不会自动解决，需用户手动处理冲突文件后提交
- 存在未完成的合并时，Pull 操作会被阻止，并提供中止选项
- 本地有未提交改动时，Pull 可能会失败，建议先提交或暂存（stash）本地改动
- Pull 完成后自动刷新文件树和状态栏
- 当前分支有上游跟踪时，直接使用上游配置；没有时让用户选择远端
