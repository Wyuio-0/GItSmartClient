# Merge 功能实现文档

## 功能概述

实现工具栏中的 Merge 按钮，支持将本地分支或远程分支合并到当前分支。

## 涉及文件

- `gitservice.h` / `gitservice.cpp` - GitService 层新增 merge 相关方法
- `merge_dialog.h` / `merge_dialog.cpp` / `merge_dialog.ui` - 合并对话框（选择要合并的分支）
- `mainwindow.ui` - 新增 Merge 工具栏 action
- `mainwindow.cpp` - Merge 按钮业务逻辑
- `gitclient.pro` - 新增源文件注册

## 实现细节

### 1. GitService 层

新增三个静态方法：

- `mergeBranch(const QString &repoPath, const QString &branchName)`
  - 执行 `git merge --no-edit <branch>`
  - `--no-edit` 参数禁止弹出编辑器，直接使用默认合并提交信息
  - branchName 支持本地分支名（如 `dev`）和远程分支名（如 `origin/main`）

- `abortMerge(const QString &repoPath)`
  - 执行 `git merge --abort`
  - 用于中止未完成的合并操作

- `isMergeInProgress(const QString &repoPath)`
  - 执行 `git rev-parse --verify -q MERGE_HEAD`
  - 返回 true 表示当前存在未完成的合并

### 2. MergeDialog 合并对话框

参考 BranchDialog 的设计，提供两个视图：

**本地分支视图**：
- 列表展示所有本地分支
- 当前分支用 `●` 标记并加粗
- 双击或点击"合并"按钮执行合并

**远程分支视图**：
- 树形结构展示所有远程分支（按 remote 分组）
- 双击分支或点击"合并"按钮执行合并

**公共功能**：
- 搜索框：按关键字过滤分支
- 合并前弹出确认对话框

### 3. MainWindow 业务逻辑

Merge 按钮（actionMerge）触发流程：

1. **仓库检查**：未打开仓库时提示并返回
2. **未完成合并检查**：
   - 若检测到存在未完成的合并（MERGE_HEAD 存在）
   - 弹出确认框询问是否中止当前合并
   - 用户选择"是"则执行 `git merge --abort` 并刷新状态
3. **打开合并对话框**：用户选择要合并的分支
4. **分支校验**：
   - 未选择分支则返回
   - 选中的分支是当前分支则提示"无需合并"
5. **执行合并**：调用 `GitService::mergeBranch`
6. **结果处理**：
   - **成功**：提示合并成功，刷新文件树和状态栏
   - **冲突**：检测到 "CONFLICT" / "conflict" 关键字时，提示冲突详情，刷新文件状态
   - **其他错误**：显示错误信息

## 使用方式

1. 打开一个 Git 仓库
2. 点击工具栏的 **Merge** 按钮
3. 在弹出的对话框中选择"本地分支"或"远程分支"视图
4. 选中要合并的分支，点击"合并"按钮（或双击分支）
5. 确认合并操作
6. 查看合并结果

## 注意事项

- 合并操作使用 `--no-edit` 参数，不会弹出编辑器
- 产生冲突时不会自动解决，需用户手动处理冲突文件后提交
- 存在未完成的合并时，新的合并操作会被阻止，并提供中止选项
- 合并完成后自动刷新文件树和状态栏
