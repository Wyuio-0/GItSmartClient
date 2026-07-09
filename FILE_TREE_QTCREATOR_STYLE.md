# 文件树 Qt Creator 风格改造

将左侧文件树从按目录结构展示改为按文件类型分组的 Qt Creator 风格展示，同时保留所有文件状态功能。

---

## 目标效果

参考 Qt Creator 项目面板的展示方式：

```
gitclient [main]          ← 根节点：仓库名 + 当前分支
├── gitclient.pro         ← 根目录下的非代码文件
├── 头文件/                ← 分类：头文件（.h/.hpp）
│   ├── mainwindow.h
│   └── gitservice.h
├── 源文件/                ← 分类：源文件（.cpp/.c）
│   ├── mainwindow.cpp
│   └── gitservice.cpp
└── 界面文件/              ← 分类：界面文件（.ui）
    └── mainwindow.ui
```

## 涉及文件

| 文件 | 改动 |
|------|------|
| `gitservice.h` | 新增 `getCurrentBranch(repoPath)` 声明 |
| `gitservice.cpp` | 实现 `getCurrentBranch`：调用 `git rev-parse --abbrev-ref HEAD` |
| `mainwindow.cpp` | 重写 `refreshFileTree`：按文件扩展名分类，构建 Qt Creator 风格树结构 |

## 核心实现

### 1. `GitService::getCurrentBranch`

```cpp
QString GitService::getCurrentBranch(const QString &repoPath)
{
    const Result result = runGitCommand(repoPath,
        QStringList{"rev-parse", "--abbrev-ref", "HEAD"}, 3000);
    if (!result.success) return QString();
    const QString branch = result.standardOutput.trimmed();
    if (branch == "HEAD") return QString(); // detached HEAD
    return branch;
}
```

### 2. 文件分类逻辑

```
按扩展名分类：
  .h / .hpp / .hxx     →  头文件
  .cpp / .cc / .cxx / .c  →  源文件
  .ui                  →  界面文件
  其他（无子目录）      →  根文件（直接挂在根节点下）
  其他（含子目录）      →  其他文件
```

### 3. 树结构构建

```
rootItem (仓库名 [分支])
├── rootFiles...          （根目录文件，如 .pro）
├── 头文件                （headerFiles）
│   └── fileItems...
├── 源文件                （sourceFiles）
│   └── fileItems...
├── 界面文件              （uiFiles）
│   └── fileItems...
└── 其他文件              （otherFiles，含子目录文件）
    └── fileItems...
```

## 保留的功能

- ✅ 文件名搜索过滤（`editFileSearch`）
- ✅ 只看变更文件过滤（`checkChangedOnly`）
- ✅ 文件状态颜色（绿色未跟踪、红色修改、青色新增、灰色删除）
- ✅ 状态列显示（`describeStatus`）
- ✅ 右键菜单（文件状态查看）
- ✅ 底部「N 个文件未提交」统计
- ✅ 状态栏 `↑M ↓U` 统计
- ✅ 焦点回来自动刷新

## 验证方式

1. 打开仓库 → 根节点显示 `仓库名 [分支名]`
2. 根节点下直接显示 `.pro` 等根目录文件
3. 「头文件」分类包含所有 `.h` 文件
4. 「源文件」分类包含所有 `.cpp` 文件
5. 「界面文件」分类包含所有 `.ui` 文件
6. 子目录中的文件归入「其他文件」
7. 搜索框输入关键字 → 过滤显示匹配文件
8. 勾选「只看变更文件」→ 隐藏无变更文件
9. 文件状态颜色与状态列正常显示