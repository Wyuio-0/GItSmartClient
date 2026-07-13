# Bug 修复报告

本次针对项目进行了系统性排查，修复了 4 个已确认的真实缺陷。所有修复均**不改变既有可用功能**，仅纠正错误行为，并已通过编译（Qt 6.11.1 MinGW 64-bit）与启动验证。

## 排查方式

- 对 `gitservice.cpp` 的输出解析、`mainwindow.cpp` 的提交/刷新/树操作流程、各对话框、自定义控件（`lightbutton` / `navbutton` / `deco_bg`）、`main.cpp` 逐一走查。
- 每条候选缺陷都独立复核代码路径后才确认；对无法复现或不成立的候选一律不改动（详见文末「已排除」）。

---

## 已修复缺陷

### 1. 设置上游分支时作用到了错误的分支（严重）

- **位置**：`branch_dialog.cpp:416`、`gitservice.cpp:619`
- **问题**：`onSetUpstreamClicked()` 先通过 `selectedBranch()` 取得用户选中的分支，但调用
  `setUpstreamBranch(repoPath, remoteBranch)` 时并未把该分支传下去。而
  `setUpstreamBranch` 执行的是 `git branch --set-upstream-to <ref>`（无分支操作数），
  git 会把上游设置到**当前 HEAD 分支**，而非用户选中的分支。
- **后果**：用户在 `main` 分支下选中 `feature` 并为其指定上游 `origin/dev`，
  弹窗提示"设置成功"，实际却修改了 `main` 的上游，`feature` 毫无变化——静默的数据错误。
- **修复**：
  - `setUpstreamBranch` 新增可选参数 `localBranch`（默认空，保持旧行为）。
    传入时命令变为 `git branch --set-upstream-to <ref> <localBranch>`。
  - 调用处改为 `setUpstreamBranch(m_repoPath, remoteBranch, branch)`，把选中分支传下去。

### 2. 克隆大仓库/慢网络时被 30 秒超时强杀（严重）

- **位置**：`clone_dialog.cpp:108`
- **问题**：`runGitCommand(...)` 未传超时参数，使用默认 `timeoutMs = 30000`（见 `gitservice.h:34`）。
  `git clone` 超过 30 秒即被 `kill`。
- **后果**：任何耗时超过 30 秒的克隆（大历史、慢网络）都会被强制中断，报"克隆失败"，
  并可能在磁盘上残留半成品目录。
- **修复**：克隆调用改用 600000（10 分钟）超时。

### 3. AI 请求忽略用户配置的超时时间（功能性）

- **位置**：`ai_helper.cpp:94`、`ai_settings_dialog.cpp`（写入配置处）
- **问题**：AI 设置对话框允许用户配置超时（5–120 秒）并通过 `saveAIConfig` 持久化，
  但 `askAI()` 内部把 `setTransferTimeout` 硬编码为 30000ms，`getAITimeout()` 保存的值从未被使用。
- **后果**：用户把超时调大（如 120 秒）以适配慢模型/长响应，设置被保存却完全无效，
  请求仍在 30 秒被切断。
- **修复**：
  - `askAI()` 新增 `int timeoutMs = 30000` 参数（默认值与旧行为一致，不影响其他潜在调用）。
  - `setTransferTimeout(timeoutMs > 0 ? timeoutMs : 30000)`。
  - `mainwindow.cpp` 两处调用（AI 生成提交信息、AI 代码审查）改为传入 `getAITimeout() * 1000`。

### 4. 分支列表混入伪造的 `origin/HEAD` 条目（轻微）

- **位置**：`gitservice.cpp:519`（`listBranches`）
- **问题**：`git branch -a` 会输出符号引用行 `remotes/origin/HEAD -> origin/main`。
  解析时未跳过此类 `->` 行，导致产生一个名为 `origin/HEAD -> origin/main` 的伪分支条目。
- **后果**：克隆得到的仓库中，分支列表里会多出一条无法切换/无意义的"分支"，干扰用户。
- **修复**：解析循环中遇到包含 ` -> ` 的行直接跳过。

---

## 已排除的候选（不构成缺陷，未改动）

- **`ai_settings_dialog` 测试连接超时为 0 导致永久挂起**：`spinTimeout` 在 `.ui` 中
  `minimum=5`，取值 0 不可达，不成立。
- **AI 结果处理存在"无限追加循环"**：经逐行核对 `mainwindow.cpp:716-726` 为提示词
  字符串拼接，不存在该循环（系某次自动化分析的误报）。
- **`askAI` / 测试连接中 `QNetworkReply` 内存泄漏**：`reply` 由栈上的
  `QNetworkAccessManager` 作为父对象持有，随其析构自动释放，无泄漏。
- **`lightbutton.cpp:42` 在类型判断前进行 C 风格转型**：`mouseEvent` 指针仅在
  类型受保护的分支内被解引用，不会崩溃，仅为风格问题。
- **AI 调用采用 `QEventLoop` 同步阻塞 UI**：此为项目既有设计且功能可用；
  改为异步属行为变更，依"不改变既有可用功能"原则未作改动（仅通过 #3 让超时可控）。

---

## 验证

- `mingw32-make -f Makefile.Debug`：编译通过，无 error。
- 生成的 `gitclient.exe` 启动运行正常，无崩溃。
- 所有改动仅新增可选参数（带默认值）或修正错误取值，未删除或改变任何既有正常功能的调用签名与行为。
