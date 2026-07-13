# 冲突查看与手动解决功能

在运行程序中现在可以**看到冲突文件**、**查看冲突内容**并**手动选择解决方式**。本功能不改变任何既有可用功能。

## 为什么之前看不到冲突（根因）

`onRefreshFileStatus()` 在**每次刷新**时都会执行 `git add .`（mainwindow.cpp）。
合并/拉取产生冲突后会立即触发一次刷新，于是带冲突标记的文件被 `git add .` 自动暂存，
其"未合并（UU）"状态被清除——冲突 UI（红色图标、⚠ 警示、右键菜单）因此永远不会出现，
用户既看不到也无法手动解决冲突。

## 本次改动

### GitService（gitservice.h / gitservice.cpp）
- 新增 `listConflictedFiles()`：`git diff --name-only --diff-filter=U` 列出冲突文件。
- 新增 `hasConflicts()`：是否存在冲突文件。
- 新增 `getConflictContent()`：读取冲突文件工作区内容（含 `<<<<<<< / ======= / >>>>>>>` 标记）。

### 刷新逻辑（mainwindow.cpp `onRefreshFileStatus`）
- **关键修复**：当"合并进行中(MERGE_HEAD)"或"存在冲突文件"时，**跳过** `git add .`。
  这样冲突文件的 `UU` 状态得以保留，冲突才能被看见和解决。
- 无冲突时行为完全不变（仍自动暂存全部变更）。

### 文件列表（`describeStatus`）
- 冲突文件状态显示为醒目的「⚠ 冲突」，而非晦涩的「UU」。
- 顶部状态栏原本就有的「⚠ 冲突文件：N 个」警示现在会正常出现。

### 冲突内容预览（`showFileDiff` + 新增 `formatConflictAsHtml`）
- 单击冲突文件，右侧预览区显示文件完整内容并对三段高亮：
  - **绿色** = 我们的版本（`<<<<<<< HEAD` 到 `=======`）
  - **蓝色** = 他们的版本（`=======` 到 `>>>>>>>`）
  - 标记行以高亮背景标出。
- 标题显示「文件名 (冲突 — 请解决)」。

### 右键菜单（冲突文件）
- 使用我们的版本 (ours)
- 使用他们的版本 (theirs)
- **在编辑器中打开手动编辑…**（用系统默认程序打开，手改后再"标记为已解决"）
- 标记为已解决 (git add)
- 中止合并 (放弃所有冲突) —— 执行 `git merge --abort`，带二次确认

### 提示文案
- 合并/拉取冲突弹窗现在会指引用户到左侧列表 + 右键菜单完成解决。

---

## 如何验证是否正确

已为你准备好一个**带冲突的演示仓库**：`D:\Dev\project\git_final\conflict_demo`
（`readme.txt` 与 `config.ini` 两个文件均处于冲突状态，合并进行中）。

运行程序：`git_ui\build\Desktop_Qt_6_11_1_MinGW_64_bit_Debug\debug\gitclient.exe`

### 步骤

1. **打开仓库**：文件 → 打开仓库，选择 `D:\Dev\project\git_final\conflict_demo`。
2. **看到冲突**：左侧文件列表中 `readme.txt`、`config.ini` 状态列显示「⚠ 冲突」；
   顶部状态栏显示「⚠ 冲突文件：2 个」。
   ✅ 验证点：冲突文件可见（这是之前完全看不到的）。
3. **查看冲突内容**：单击 `readme.txt`，右侧预览区应显示：
   ```
   Title
   <<<<<<< HEAD
   Hello from MAIN branch      ← 绿色（我们的）
   =======
   Hello from FEATURE branch   ← 蓝色（他们的）
   >>>>>>> feature
   Footer
   ```
   ✅ 验证点：三段颜色区分清晰，标记行高亮。
4. **手动选择解决方式**（任选其一验证）：
   - 右键 `config.ini` → **使用我们的版本**：状态变为已暂存，「⚠ 冲突」消失。
   - 右键 `readme.txt` → **使用他们的版本**：同上。
   - 或右键 → **在编辑器中打开手动编辑**：删掉标记保留想要内容并保存，再右键 → **标记为已解决**。
   ✅ 验证点：每解决一个，冲突计数减少；刷新后**不会**再变回冲突（证明 auto-add 不再破坏冲突态）。
5. **完成合并**：两个文件都解决后，顶部不再显示冲突。
   在提交信息框输入任意内容 → 点击提交。
   ✅ 验证点：提交成功，合并完成（`.git\MERGE_HEAD` 消失）。
6. **中止路径（可选，需重建冲突）**：右键任一冲突文件 → **中止合并** → 确认。
   ✅ 验证点：仓库回到合并前状态，工作区干净。

### 命令行交叉验证（可选）

在仓库目录执行，与界面显示应一致：
```bash
git status --porcelain          # 冲突文件显示 UU
git diff --name-only --diff-filter=U   # 列出所有冲突文件
```

### 回归验证（确认未破坏既有功能）

- 打开一个**无冲突**的普通仓库：修改文件后仍会像以前一样自动纳入暂存并可提交
  （证明 `git add .` 的既有行为在非冲突场景下不变）。

### 重新生成演示冲突仓库

如果演示仓库已被解决/清理，可用以下命令重建：
```bash
TDIR="D:/Dev/project/git_final/conflict_demo"
rm -rf "$TDIR" && mkdir -p "$TDIR" && cd "$TDIR"
git init -q && git config user.email demo@demo.com && git config user.name demo
printf 'Title\nHello World\nFooter\n' > readme.txt
printf 'shared config\nvalue = 1\n' > config.ini
git add . && git commit -qm init
git checkout -qb feature
printf 'Title\nHello from FEATURE branch\nFooter\n' > readme.txt
printf 'shared config\nvalue = 999\n' > config.ini
git commit -qam "feature"
git checkout -q master 2>/dev/null || git checkout -q main
printf 'Title\nHello from MAIN branch\nFooter\n' > readme.txt
printf 'shared config\nvalue = 2\n' > config.ini
git commit -qam "main"
git merge feature   # 产生冲突
```
