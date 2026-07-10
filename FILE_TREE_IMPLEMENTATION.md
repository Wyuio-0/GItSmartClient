# 文件树与真实文件状态功能实现说明

本功能把左侧栏原本“扁平的文件列表”替换为按目录结构分组的“文件树”，并让每一个树节点的“状态”列与当前仓库的真实变更保持一致。状态数据的来源是 `git status --porcelain=v1`。

---

## 1. 目标行为

- 在左侧「文件目录」中，所有有状态的文件（修改、新增、删除、重命名、未跟踪、冲突等）以“树”形式展示；
- 每个文件节点在第二列展示 `XY` 状态码，X 表示索引/暂存区状态，Y 表示工作树状态；
- 不同状态使用不同颜色：未跟踪（绿）、修改（红）、新增（青）、删除（灰）；目录节点保留深色蓝色，便于视觉识别；
- 提供「搜索文件名」文本框，支持在所有有状态文件中按关键字过滤；
- 提供「只看变更文件」复选框（目前与默认行为一致，但保留未来筛选未变更的已跟踪文件的需求）；
- 提供「刷新」按钮，用户可在 git 外部工具修改后手动刷新状态；
- 底部显示“N 个文件未提交”总计数，同时状态栏显示“↑已跟踪变更 / ↓未跟踪”的概览；
- 文件节点右键菜单可弹出“查看文件状态”，确认其真实状态；
- 未打开仓库时，显示占位“（尚未打开仓库）”。

其他功能（打开仓库、初始化、克隆、分支、推送等）保持原有行为不变。

---

## 2. 涉及文件与改动

| 文件 | 主要改动 |
|------|---------|
| `gitservice.h` | 新增 `FileStatus` 结构；声明 `findGitExecutable`（private）；新增静态方法 `readFileStatus(repoPath, files, errorHint)`； |
| `gitservice.cpp` | 实现 `readFileStatus`，调用 `git status --porcelain=v1 --untracked-files=normal --ignored=no`，解析输出并填入 `files` 数组；正确处理 `R old -> new` 行；过滤 `!!` 忽略文件； |
| `mainwindow.ui` | 将 `listFiles` 替换为 `treeFiles`（`QTreeWidget`），新增 2 列：路径、状态； |
| `mainwindow.h` | 新增成员 `QVector<GitService::FileStatus> m_cachedStatus`，新增私有方法 `onRefreshFileStatus / onTreeItemClicked / onTreeItemContextMenuRequested / describeStatus / summarizeAggregatedStatus / isChangedOnlyFilter / searchKeyword`； |
| `mainwindow.cpp` | 构造函数中设置 `treeFiles` 列头与样式、初始化状态栏、建立按钮信号；移除 `FileEntry` 相关代码；重构 `openRepositoryPrototype`；新增 `onRefreshFileStatus` 以获取最新 git 状态；`refreshFileTree` 按路径逐级构建树节点；`refreshStatusBar` 从 `m_cachedStatus` 汇总统计； |

---

## 3. 关键实现细节

### 3.1 为什么选择 `git status --porcelain=v1`

- `porcelain` 输出是“面向机器、稳定格式”，不同 Git 版本保持一致；
- v1 格式固定为：每行 `XY  PATH`；对重命名/复制为 `XY ORIG_PATH -> NEW_PATH`；
- 第一列 X 表示索引/暂存区状态，第二列 Y 表示工作树状态；
- 常见组合：
  - `M ` / ` M` — 修改（索引 / 工作树）
  - `A ` / ` A` — 新增
  - `D ` / ` D` — 删除
  - `R ` / ` R` — 重命名（需要解析 `->` 后的新路径）
  - `??` — 未跟踪
  - `!!` — 忽略（不参与统计）
  - `UU` / `AA` / `DD` — 冲突（暂不展示真实 diff，只计数）
- 不需要解析 `git ls-files` 或 `git diff --name-only`，减少命令调用次数。

### 3.2 `GitService::readFileStatus` 的实现要点

- 先清空 `files`，避免上次缓存残留；
- 调用 `GitService::runGitCommand`，统一获取 `standardOutput` / `standardError`；
- 按 `\n` 切分输出行；
- 对每行：
  - 取前两字符作为 X、Y；
  - `path = line.mid(3)`；
  - 若包含 ` -> `，认为是重命名，取 `->` 后的新路径；
  - 对以双引号括起的路径做简单去引号处理；
  - 将 `FileStatus{path, x, y}` 加入 `files`；
- 返回调用结果对象（成功/失败 + 文本），供 UI 展示错误。

### 3.3 MainWindow 中的“文件树构建”

- 使用 `QMap<QString, QTreeWidgetItem*>` 作为目录节点的字典：
  - key 为相对路径前缀（如 `src/utils`）；
  - value 为已创建的目录节点指针。
- 对每个有状态文件：
  - 按 `/` 切分；
  - 逐级遍历除最后一段外的目录名：若该前缀不存在，则新增一个目录节点并放入字典；
  - 最后一段作为文件节点挂到最深一层的目录节点下。
- 文件节点的自定义 role：
  - `Qt::UserRole`（`FullPathRole`）：仓库根相对路径，例如 `src/utils/fs.cpp`；
  - `Qt::UserRole+1`（`KindRole`）：字符串 `"dir"` 或 `"file"`，用于点击与右键菜单判断。
- 构建完后自动展开第一层节点，让用户快速看到核心目录。

### 3.4 状态汇总与状态栏

- `summarizeAggregatedStatus` 遍历 `m_cachedStatus`：
  - `??` → untracked；
  - `M` / `A` / `D` / `R` / `U` 等按最高优先级归类；
  - `!!` 被忽略文件不计入任何统计；
  - 输出类似“修改 3，未跟踪 2，删除 1”。
- `refreshStatusBar` 在状态栏同时展示：仓库路径、`↑M ↓U`、当前操作状态。

### 3.5 过滤器 & 搜索

- `searchKeyword()`：读取 `editFileSearch` 内容；
- `isChangedOnlyFilter()`：读取 `checkChangedOnly`；
- 两者均通过再次调用 `refreshFileTree` 触发重建；
- 为避免递归信号导致性能问题，刷新时使用 `blockSignals(true)` 然后再还原。

### 3.6 避免与 UI 元素（listFiles）的耦合

- 原设计中使用 `QListWidget`（`listFiles`）来展示扁平文件列表；
- 本次改动直接移除 `listFiles` 的读写，改为在 UI 中替换为 `treeFiles`，并在 `mainwindow.cpp` 中不再存在对它的引用；
- `.ui` 中的 `listFiles` 被重命名/替换为 `treeFiles`，无需同时维护两套控件。

---

## 4. 可复用到未来 Git 操作的经验

- **统一入口**：后续实现 `git add / git reset / git commit / git push` 等命令时，优先在 `GitService` 中以静态方法封装，只暴露结构化结果（而非原始 stdout），便于 UI 调用；
- **状态缓存更新机制**：完成每次真实操作后，建议重新调用 `onRefreshFileStatus`，让文件树与状态计数保持一致；
- **使用 `porcelain` 而非 human output**：对于机器解析，永远使用 `--porcelain=v1` / `--porcelain=v2` 等格式，避免为不同语言配置而编写不同正则；
- **Qt 树构建的通用模式**：使用 `QMap<path, item*>` 构建“按路径分割”的树形结构，能避免递归函数和重复节点；可复用在日志显示、子模块树等场景；
- **status 字符颜色映射**：为不同状态使用不同颜色，对用户直观且容易在其他视图（提交面板、diff 面板）复用。

---

## 5. 未来可以扩展的点

- 在“提交”面板实现时，可使用 `m_cachedStatus` 作为“可暂存项”的列表源；
- 在“diff”页面中，可按文件节点点击跳转查看该文件的变更；
- 在 `git status --porcelain=v2` 下解析更多信息（例如文件类型、重命名的相似度、重命名来源路径等），以更细粒度展示；
- 支持「未变更文件」选项：调用 `git ls-files` 列出所有已跟踪文件，并标记为“无变更”；
- 支持搜索大小写不敏感；
- 文件节点支持拖拽与上下文菜单（暂存、取消暂存、还原、忽略等）。

以上是本次“文件树 & 真实文件状态”功能的实现细节说明。
