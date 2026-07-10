# Diff 可视化查看功能实现文档

## 功能概述

严格遵循 `git diff` 命令的行为，实现单文件变更内容的可视化查看。点击左侧文件树中的任意文件，右侧栏自动显示该文件的 Diff 内容，仅显示变更部分（与 `git diff` 输出完全一致），支持 GitHub 风格的颜色区分。

## 修改的文件

### 1. gitservice.h / gitservice.cpp

新增 `getFileDiff` 静态方法：

```cpp
static Result getFileDiff(const QString &repoPath,
                           const QString &filePath,
                           bool staged = false);
```

**说明**：
- 执行 `git diff [--cached] -- <file>` 获取指定文件的 diff 内容
- `staged=false`（默认）：查看工作区 vs 暂存区的差异（等价于 `git diff -- <file>`）
- `staged=true`：查看暂存区 vs HEAD 的差异（等价于 `git diff --cached -- <file>`）
- 超时时间 10 秒

### 2. mainwindow.ui

改造右侧面板的 `pageFilePreview` 页面：

- 将标题从"文件内容"改为"变更详情 (Diff)"
- 新增 `labelPreviewFileName`：显示当前查看的文件名（暂存区变更时标注"已暂存"）
- 将 `plainTextFileContent` 替换为 `textDiffView`（QTextEdit）：
  - 只读模式
  - 等宽字体（Consolas, Courier New, monospace）
  - 字号 10pt
  - 不自动换行
- "关闭预览"按钮改为"关闭"

### 3. mainwindow.h

新增私有方法声明：

```cpp
void onCloseDiffView();          // 关闭 Diff 视图
void showFileDiff(const QString &filePath);  // 显示指定文件的 diff
QString formatDiffAsHtml(const QString &diffText) const;  // diff 转彩色 HTML
```

### 4. mainwindow.cpp

**核心改动**：

#### (1) setupConnections 中新增连接

```cpp
connect(ui->buttonClosePreview, &QPushButton::clicked, this, &MainWindow::onCloseDiffView);
```

#### (2) onTreeItemClicked 增强

点击文件时调用 `showFileDiff(path)` 显示 diff。

#### (3) onCloseDiffView

关闭 Diff 视图，切回历史节点页面，清空内容。

#### (4) showFileDiff

严格遵循 `git diff` 行为：

1. 切换右侧面板到 Diff 视图
2. 设置文件名标签
3. 先获取工作区 diff（`git diff -- <file>`）：工作区 vs 暂存区
4. 若工作区无变更且暂存区有变更，获取暂存区 diff（`git diff --cached -- <file>`）
5. 都没有变更时，显示"该文件无变更"提示（**不显示原文**，与 git diff 行为一致）
6. 暂存区变更时，在文件名后标注"(已暂存)"
7. 有 diff 内容时，调用 `formatDiffAsHtml` 渲染彩色视图

#### (5) formatDiffAsHtml

将 git diff 原始文本转换为带颜色的 HTML（GitHub 风格配色）：

| 行类型 | 文字颜色 | 背景色 | 说明 |
|--------|---------|--------|------|
| diff --git | #586069 | #f6f8fa | diff 文件名头部，加粗 |
| index / --- / +++ | #586069 | #f6f8fa | diff 元信息 |
| @@ hunk 头 | #6f42c1 | #f8f5ff | 变更块位置标识 |
| 新增行（+） | #22863a | #e6ffed | 新增的代码行 |
| 删除行（-） | #b31d28 | #ffeef0 | 删除的代码行 |
| 上下文行 | #24292e | #ffffff | 未变更的上下文 |

**注意**：`+++` 和 `---` 作为 diff 头部的文件标识行，按头部样式显示，不按新增/删除行样式显示。

## 使用方式

1. 打开 Git 仓库
2. 在左侧文件树中点击任意文件
3. 右侧栏自动切换到"变更详情 (Diff)"视图
4. 查看彩色高亮的 diff 内容（仅显示变更部分）
5. 点击"关闭"按钮返回历史节点视图

## 功能特性

- **严格遵循 git diff**：输出内容与命令行 `git diff` 完全一致，仅显示变更部分
- **自动检测变更类型**：优先显示工作区变更，无则显示暂存区变更
- **暂存区标识**：暂存区的变更在文件名后标注"(已暂存)"
- **无变更提示**：无变更的文件显示"该文件无变更"，不显示原文
- **GitHub 风格配色**：柔和、专业、易读的颜色方案
- **等宽字体**：使用 Consolas 等宽字体，代码对齐清晰
- **不自动换行**：水平滚动查看长行，保持代码格式
- **行高优化**：1.6 倍行高，阅读更舒适
- **零侵入**：不影响现有文件树、搜索过滤等功能
