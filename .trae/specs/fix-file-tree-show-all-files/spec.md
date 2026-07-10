# 文件树展示所有仓库文件 Spec

## Why
当前左侧文件树仅显示 `git status --porcelain` 中有状态变更的文件（修改、新增、未跟踪等），未变更的已跟踪文件从不显示。用户期望看到仓库中所有文件（含未变更文件），以便浏览完整目录结构。

## What Changes
- 文件树数据源从仅 `git status --porcelain` 扩展为 `git ls-files`（已跟踪文件）+ `git status --porcelain`（未跟踪文件）的并集
- 新增 `GitService::listTrackedFiles(repoPath)` 方法，封装 `git ls-files`
- `MainWindow::onRefreshFileStatus` 中合并两个数据源
- `MainWindow::refreshFileTree` 中为无变更的已跟踪文件显示「无变更」状态
- 搜索与「只看变更文件」过滤器保持原有行为

## Impact
- Affected specs: 文件树展示
- Affected code: `gitservice.h`, `gitservice.cpp`, `mainwindow.h`, `mainwindow.cpp`

## ADDED Requirements
### Requirement: 文件树显示仓库所有文件
系统 SHALL 在左侧文件树中展示仓库内所有文件，包括未变更的已跟踪文件、有变更的已跟踪文件以及未跟踪文件。

#### Scenario: 仓库包含未变更的已跟踪文件
- **WHEN** 用户打开一个已有提交记录的仓库
- **THEN** 左侧文件树显示所有已跟踪文件，未变更文件标注为「无变更」

#### Scenario: 仓库包含混合状态文件
- **WHEN** 仓库中同时存在已修改、未跟踪和无变更文件
- **THEN** 文件树同时显示这三类文件，各自标注对应状态码

#### Scenario: 只看变更文件过滤器
- **WHEN** 用户勾选「只看变更文件」
- **THEN** 文件树过滤掉无变更的已跟踪文件，仅显示有状态变更的文件

#### Scenario: 空仓库
- **WHEN** 仓库刚初始化无任何文件
- **THEN** 文件树显示提示「（当前没有文件）」

## MODIFIED Requirements
### Requirement: GitService 文件状态读取
原 `readFileStatus` 仅解析 `git status --porcelain`。现新增 `listTrackedFiles` 方法解析 `git ls-files`，两者在 UI 层合并。

### Requirement: MainWindow 刷新流程
`onRefreshFileStatus` 中新增 `git ls-files` 调用，与 `git status --porcelain` 结果合并后存入 `m_cachedStatus`。