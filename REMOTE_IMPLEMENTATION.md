# 远端仓库管理功能实现

点击工具栏「Remote」按钮后打开远端管理对话框，提供**列出/添加/删除远端仓库**功能。

---

## 界面结构

```
+----------------------------------------+
| 远端名称               | URL            | ← Table
+----------------------------------------+
| comboActions  | 刷新 | 关闭         | ← 底部栏
+----------------------------------------+

comboActions 下拉框：
  - 添加远端仓库
  - 删除远端仓库
```

**添加远端仓库**：
- 下拉选「添加远端仓库」→ 弹出子对话框输入名称和 URL → 确认后调用 `git remote add <name> <url>` → 刷新表格。

**删除远端仓库**：
- 在表格中选中一行 → 下拉选「删除远端仓库」→ 确认删除 → 调用 `git remote remove <name>` → 刷新表格。

**刷新**：
- 点击「刷新」按钮，重新调用 `git remote -v` 刷新表格内容。

---

## 涉及文件

| 文件 | 改动 |
|------|------|
| `gitservice.h` | 新增 `struct RemoteInfo` 及 `listRemotes/addRemote/removeRemote` 声明 |
| `gitservice.cpp` | 实现上述三个方法：解析 `git remote -v` 输出为 name/fetchUrl/pushUrl |
| `remote_dialog.h` / `remote_dialog.cpp` / `remote_dialog.ui` | 新增对话框：表格显示远端列表，下拉栏选择操作，弹窗输入参数，执行后刷新 |
| `mainwindow.cpp` | 绑定 `m_remoteAction` 到打开 RemoteDialog，检查必须打开仓库 |
| `gitclient.pro` | 加入新源文件和 UI 文件 |

---

## 核心实现

### 1. GitService 新增方法

```cpp
struct RemoteInfo {
    QString name;
    QString fetchUrl;
    QString pushUrl;
};

// 解析 git remote -v 输出：每行 name\turl (fetch) 或 name\turl (push)
// 每个远端合并成一个结构：fetchUrl/pushUrl，缺 pushUrl 则复用 fetchUrl
Result listRemotes(repoPath, remotes, errorHint);

// git remote add <name> <url>
Result addRemote(repoPath, name, url);

// git remote remove <name>
Result removeRemote(repoPath, name);
```

### 2. RemoteDialog 布局

- `tableRemotes` 是 `QTableWidget`，两列：「远端名称」和「URL」；
- 「操作」下拉框：添加 / 删除；
- 点击「添加」时弹出模态子对话框，输入名称 + URL；
- 点击「删除」时需要先在表格选一行，再确认删除；
- 「刷新」按钮重新加载远端列表。

### 3. 与 mainwindow 集成

点击工具栏「Remote」按钮：
- 若当前未打开仓库 → 弹窗提示「请先打开仓库」；
- 若已打开仓库 → 弹出 `RemoteDialog(repoPath, this)` → `exec()`；
- 对话框关闭后回到主窗口。

---

## 用户交互流程

1. 用户打开一个仓库（已存在远端）；
2. 点击工具栏「Remote」按钮；
3. 对话框打开，表格列出所有远端；
4. 用户点下拉选「添加远端仓库」；
5. 弹出子对话框输入名称和 URL；
6. 点击「添加」→ git 执行添加，成功后刷新表格；
7. 如需删除 → 在表格选远端行 → 下拉选「删除远端仓库」→ 确认后执行并刷新；
8. 完成后点击「关闭」回到主窗口。

---

## 验证要点

- [ ] 未打开仓库点击 Remote → 弹窗提示正确；
- [ ] 无远端仓库 → 表格显示「（当前没有远端仓库）」；
- [ ] 添加远端 → 输入名称 URL → 成功后表格新增一行；
- [ ] 删除远端 → 选中后确认删除 → 成功后表格移除该行；
- [ ] 刷新按钮 → 重新加载列表；
- [ ] 添加失败（名称已存在）→ 弹窗显示 git 错误信息；
- [ ] 删除失败（名称不存在）→ 弹窗显示 git 错误信息；
- [ ] 原有功能（commit/刷新/文件树）保持不变。