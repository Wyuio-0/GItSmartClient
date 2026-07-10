# 提交历史视图功能实现文档

## 功能概述

在右侧栏实现了提交历史视图，支持提交列表展示、提交详情查看（作者、时间、描述）以及提交 diff 查看。完全复用现有的右侧栏 `stackedRightPanel` 结构，不影响文件 Diff 视图等其他功能。

## 修改的文件

### 1. gitservice.h

新增提交历史数据结构和三个静态方法：

```cpp
struct CommitInfo {
    QString hash;          // 完整 hash
    QString shortHash;     // 短 hash（7位）
    QString author;        // 作者
    QString email;         // 邮箱
    QString date;          // 日期时间
    QString message;       // 提交说明（第一行）
    QString fullMessage;   // 完整提交说明
};

static Result getCommitLog(const QString &repoPath,
                            QVector<CommitInfo> *commits,
                            int maxCount = 50,
                            QString *errorHint = nullptr);

static Result getCommitDetail(const QString &repoPath,
                               const QString &commitHash,
                               CommitInfo *commit,
                               QString *errorHint = nullptr);

static Result getCommitDiff(const QString &repoPath,
                             const QString &commitHash);
```

### 2. gitservice.cpp

**getCommitLog**：
- 执行 `git log --pretty=format:... --date=iso -n <count>`
- 使用特殊分隔符（\x1f 字段分隔、\x1e 提交分隔）便于解析
- 默认返回最近 50 条提交

**getCommitDetail**：
- 执行 `git show -s --pretty=format:... --date=iso <hash>`
- 获取单个提交的详细信息

**getCommitDiff**：
- 执行 `git show <hash>`
- 返回提交的完整 diff 内容
- 超时 15 秒

### 3. mainwindow.ui

改造 `pageHistoryView` 页面，采用垂直分割布局：

**上半部分：提交列表**
- 标题"提交历史" + 刷新按钮
- `treeHistory`：QTreeWidget 展示提交列表
  - 每行显示：短 hash + 提交信息 + 作者 + 日期
  - 交替行颜色、统一行高、无边根部装饰

**下半部分：提交详情**
- 提交详情标题
- 元信息卡片（浅灰背景）：
  - 提交：短 hash（tooltip 显示完整 hash）
  - 作者：姓名 + 邮箱
  - 日期：ISO 格式时间
- 提交说明（可选中复制）
- 变更内容标题
- `textCommitDiff`：QTextEdit 显示彩色 diff
  - 只读、等宽字体、不自动换行

### 4. mainwindow.h

新增三个私有方法：

```cpp
void loadCommitHistory();    // 加载提交历史列表
void onCommitSelected(QTreeWidgetItem *item);  // 选中提交时显示详情
void onRefreshHistory();     // 刷新提交历史
```

### 5. mainwindow.cpp

**setupConnections 新增连接**：
- `treeHistory::itemClicked` → `onCommitSelected`
- `buttonRefreshHistory::clicked` → `onRefreshHistory`

**构造函数**：
- 设置 `splitterHistory` 初始大小 280:420

**打开/初始化/克隆仓库后**：
- 调用 `loadCommitHistory()` 加载提交历史

**loadCommitHistory()**：
- 清空列表，调用 `GitService::getCommitLog` 获取最近 50 条
- 加载失败 / 无提交时显示对应提示
- 每条提交存储完整 hash 到 `Qt::UserRole`
- 默认选中第一条并自动显示详情

**onCommitSelected()**：
- 从 UserRole 取出 hash
- 调用 `getCommitDetail` 获取详情并填充到 UI
- 调用 `getCommitDiff` 获取 diff，复用 `formatDiffAsHtml` 渲染彩色视图

**onRefreshHistory()**：
- 重新加载提交历史列表

## 功能特性

- **提交列表展示**：短 hash、提交信息、作者、日期，一目了然
- **提交详情查看**：完整 hash、作者+邮箱、日期、提交说明
- **提交 diff 查看**：GitHub 风格彩色高亮，与单文件 diff 配色一致
- **刷新按钮**：手动刷新提交历史
- **默认选中**：打开仓库后默认选中最新提交并显示详情
- **可拖动分割**：上下两部分大小可通过 splitter 自由调整
- **零侵入**：不影响文件树、单文件 diff、其他任何功能
- **配色一致**：提交详情卡片风格与 Diff 颜色方案统一（#f6f8fa 浅灰背景）

## 交互说明

1. 打开 Git 仓库后，右侧默认显示提交历史视图
2. 点击列表中的任意提交，下方自动显示该提交的详情和 diff
3. 点击"刷新"按钮重新加载提交历史
4. 点击左侧文件树的文件时，右侧切换到文件 diff 视图
5. 点击文件 diff 视图的"关闭"按钮，返回提交历史视图
