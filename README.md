# 智能 Git 桌面客户端

一个基于 Qt Widgets 开发的可视化 Git 客户端，集成了仓库管理、分支操作、远程同步、提交历史图谱、差异查看、冲突处理，以及 AI 对话式 Git、AI 代码审查、AI 语义 Diff 等智能能力，帮助用户以更直观、更高效的方式完成版本管理工作。

## 项目简介

本项目面向日常开发与团队协作场景，目标是把常用 Git 工作流从命令行迁移到统一的桌面界面中，并通过 AI 能力进一步降低复杂操作门槛。  
相比传统 Git GUI，本项目不仅支持基础的仓库、提交、分支、远程操作，还额外提供：

- 自然语言驱动 Git 操作
- AI 代码审查
- AI 语义级 Diff 分析
- AI 辅助合并冲突处理
- 启动时自动检测 Git 安装状态，未安装时引导下载
- 内置帮助文档与可视化提交历史图谱

项目当前以 Windows 桌面使用场景为主，同时保留 Qt 跨平台构建能力。

## 核心特性

### 1. 仓库管理

- 打开本地仓库
- 初始化新仓库
- 克隆远程仓库
- 最近仓库记录

### 2. 文件与提交管理

- 展示工作区文件状态
- 过滤、搜索变更文件
- 文件 Diff 预览
- 暂存与提交
- AI 生成提交说明

### 3. 分支与远程协作

- 查看、创建、切换、删除分支
- 配置远程仓库
- Push / Pull / Fetch
- 绑定上游分支
- 标签管理
- Stash 管理

### 4. 合并与冲突处理

- 分支合并
- 冲突文件识别
- 冲突内容展示
- AI 辅助冲突调解
- 合并中止

### 5. 历史与可视化

- 提交历史列表
- 提交详情查看
- 提交 Diff 查看
- 类 VSCode 风格提交图谱

### 6. AI 智能功能

- `AI 对话`：用自然语言描述 Git 意图，自动生成并执行操作计划
- `AI 代码审查`：对当前变更文件执行智能审查
- `AI 语义 Diff`：从“改动目的、影响范围、潜在风险”角度理解代码变化
- `AI 冲突调解`：分析合并冲突并生成解决建议

## 技术栈

- `C++17`
- `Qt Widgets`
- `Qt Network`
- `QProcess` 调用本地 Git
- `QSettings` 持久化本地配置
- `CMake` / `qmake`
- `Qt Test` 单元测试
- `Inno Setup` Windows 安装包脚本

## 运行环境

### 必需依赖

- Git 可执行程序（应用启动时自动检测，未安装会弹出引导对话框）
- Qt 5 或 Qt 6
- 支持 C++17 的编译器

### 推荐环境

- Windows 10 / 11
- Qt 6
- Qt Creator

## 快速开始

### 方式一：使用 CMake 构建

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=<你的 Qt 路径>
cmake --build build --config Release
```

说明：

- 项目根目录提供 `CMakeLists.txt`
- 当前 `CMakeLists.txt` 中的可执行目标名为 `7`
- 如果使用多配置生成器，请从 `build/Release/` 中查找生成的可执行文件

常见 `CMAKE_PREFIX_PATH` 示例：

```bash
# Windows (MSVC)
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.8.0/msvc2022_64

# Windows (MinGW)
cmake -S . -B build -DCMAKE_PREFIX_PATH=D:/Qt/6.11.1/llvm-mingw_64
```

### 方式二：使用 qmake 构建

```bash
qmake gitclient.pro
mingw32-make
```

或直接使用 `Qt Creator` 打开 `gitclient.pro` / `CMakeLists.txt` 进行编译运行。

## 使用说明

### 1. 启动应用

应用启动后会进入欢迎页，提供以下入口：

- 打开本地仓库
- 初始化仓库
- 克隆仓库

进入工作区后，可以看到：

- 左侧文件树与文件状态
- 中间 Diff / 预览区域
- 右侧提交历史与图谱
- 顶部工具栏与快捷操作按钮

### 2. 配置 AI 能力

打开应用后，可在设置中填写：

- API 地址
- API Key
- 模型名称
- 超时时间

当前 AI 接口设计兼容 OpenAI Chat Completions 风格服务。

### 3. AI 对话式 Git

你可以直接输入自然语言，例如：

- `帮我把 main 分支合并进来`
- `撤销上一次提交`
- `把当前修改暂存起来`
- `推送到 origin`
- `查看最近 10 条提交`

系统会先生成结构化 Git 执行计划；对高风险操作会要求二次确认。

## 命令行辅助接口（gitsmart-cli）

除图形界面外，项目还提供一个独立的控制台程序 `gitsmart-cli`，把核心 AI
能力暴露为命令行子命令，便于集成到脚本或 Git Hook。它复用与 GUI 相同的核心
模块，仅依赖 Qt Core + Network（不依赖 Widgets），可独立构建运行。

### 构建

CMake 会同时生成 GUI 程序（`7`）与命令行程序（`gitsmart-cli`）：

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target gitsmart-cli
```

### 子命令

| 命令 | 说明 |
| --- | --- |
| `commit-msg` | 根据暂存区（或 `--working` 工作区）改动生成 Conventional Commits 提交信息 |
| `review <file>` | 对单个文件的改动做 AI 语义 Diff 分析，支持 `--json` |
| `ask "<prompt>"` | 向 AI 发送任意提示词，也可从标准输入读取（便于管道） |
| `config` | 查看当前生效配置，或用 `--set-url/--set-key/--set-model/--set-timeout` 写入 |

通用选项：`-C, --repo <path>` 指定仓库路径（默认当前目录）；`-h/--help`、`-v/--version`。

退出码：`0` 成功、`1` 运行错误（AI 调用失败/无输出）、`2` 用法错误、`3` 环境错误（非 Git 仓库/缺少配置）。

### 配置来源

配置优先读取环境变量，其次回退到 GUI 保存的设置（`QSettings`），便于在 CI /
Hook 等无界面环境中使用：

```
GITSMART_AI_URL      API 地址
GITSMART_AI_KEY      API 密钥
GITSMART_AI_MODEL    模型名（可选）
GITSMART_AI_TIMEOUT  超时秒数（可选）
```

### 示例

```bash
# 从暂存区生成提交信息
gitsmart-cli commit-msg -C /path/to/repo

# 语义分析某文件改动并输出 JSON
gitsmart-cli review src/main.cpp --json

# 自由问答（管道输入）
git diff | gitsmart-cli ask "用一句话总结这次改动"

# 查看/修改配置
gitsmart-cli config --set-model gpt-4o
```

### 作为 Git Hook 使用

把下面内容写入 `.git/hooks/prepare-commit-msg` 并加执行权限，即可在 `git commit`
未显式提供信息时自动填充 AI 生成的提交说明：

```sh
#!/bin/sh
# 仅在没有指定 -m / 模板来源时自动生成（$2 为空表示普通提交）
[ -z "$2" ] && gitsmart-cli commit-msg -o "$1"
```

## 单元测试

项目在 `test/` 目录中提供了基础单元测试。

### 覆盖模块

| 模块 | 测试文件 | 用例数 |
|---|---|---:|
| SemanticDiff | `test/test_semantic_diff.cpp` | 3 |
| ConflictResolver | `test/test_conflict_resolver.cpp` | 1 |
| ConversationalGit | `test/test_conversational_git.cpp` | 1 |
| 合计 |  | 5 |

### 构建与运行测试

```bash
cd test
cmake -S . -B build -DCMAKE_PREFIX_PATH=<你的 Qt 路径>
cmake --build build
cd build
ctest
```

也可以单独运行：

```bash
test_semantic_diff.exe
test_conflict_resolver.exe
test_conversational_git.exe
```

## Windows 打包

仓库提供了 `installer.iss`，可用于基于 Inno Setup 生成安装程序。

```bash
ISCC.exe installer.iss
```

默认输出：

```text
installer_output/GitUIClient-Setup-1.0.0.exe
```

说明：

- 安装脚本默认打包 `dist/` 目录内容
- 适合在完成 Qt 运行时部署后生成安装包

## 项目结构

```text
.
├─ main.cpp                         # 应用入口
├─ mainwindow.cpp/.h/.ui           # 主窗口与核心交互逻辑
├─ gitservice.cpp/.h               # Git 命令封装
├─ conversational_git.cpp/.h       # AI 对话式 Git 计划生成与解析
├─ semantic_diff.cpp/.h            # 语义 Diff 相关逻辑
├─ conflict_resolver.cpp/.h        # 冲突处理逻辑
├─ *_dialog.cpp/.h/.ui             # 各类功能对话框
├─ style.qss                       # 全局界面样式
├─ resources.qrc                   # Qt 资源配置
├─ test/                           # 单元测试
├─ installer.iss                   # Inno Setup 安装脚本
└─ *.md                            # 设计与功能说明文档
```

## 相关文档

仓库中已包含多份设计与实现文档，可结合源码一起阅读：

- [DESIGN.md](./DESIGN.md)
- [PROJECT_STATUS_ANALYSIS.md](./PROJECT_STATUS_ANALYSIS.md)
- [BRANCH_IMPLEMENTATION.md](./BRANCH_IMPLEMENTATION.md)
- [COMMIT_IMPLEMENTATION.md](./COMMIT_IMPLEMENTATION.md)
- [COMMIT_HISTORY_IMPLEMENTATION.md](./COMMIT_HISTORY_IMPLEMENTATION.md)
- [MERGE_IMPLEMENTATION.md](./MERGE_IMPLEMENTATION.md)
- [REMOTE_IMPLEMENTATION.md](./REMOTE_IMPLEMENTATION.md)
- [PULL_IMPLEMENTATION.md](./PULL_IMPLEMENTATION.md)
- [FILE_TREE_IMPLEMENTATION.md](./FILE_TREE_IMPLEMENTATION.md)
- [DIFF_VIEW_IMPLEMENTATION.md](./DIFF_VIEW_IMPLEMENTATION.md)
- [CONFLICT_FEATURE.md](./CONFLICT_FEATURE.md)

## 设计亮点

- 使用自绘标题栏、工具栏和状态图标，界面风格统一
- 通过 `QProcess` 封装 Git 命令，便于界面逻辑与 Git 操作解耦
- 内置帮助系统，支持在应用内部查看功能文档
- 对 AI 操作进行结构化解析，并对破坏性命令提供确认机制
- 支持轻量测试，覆盖语义分析、冲突处理与对话解析等关键模块

## 已实现功能概览

- [x] 打开 / 初始化 / 克隆仓库
- [x] 文件状态读取与 Diff 预览
- [x] 提交与历史查看
- [x] 分支管理
- [x] 远程仓库管理
- [x] Push / Pull / Fetch
- [x] Merge 与冲突处理
- [x] Stash 管理
- [x] 标签管理
- [x] AI 对话
- [x] AI 代码审查
- [x] AI 语义 Diff
- [x] 帮助文档
- [x] Windows 安装脚本

## 后续可扩展方向

- 完善跨平台发布流程
- 增加更多测试覆盖
- 支持更丰富的 Git 图形化操作
- 优化 AI 响应展示与交互体验
- 增加仓库设置、子模块、PR/MR 相关能力

## 注意事项

- AI 功能依赖外部大模型服务，需正确配置 API 信息
- API Key 会保存在本地配置中，请注意保管
- 某些撤销、重置、强推等操作具有风险，请谨慎执行
- 若本地路径包含特殊字符或中文，个别编译环境下可能需要额外处理

## 项目状态

项目当前已具备较完整的 Git GUI 与 AI 辅助能力，适合继续迭代完善、用于课程项目展示、功能演示或进一步工程化扩展。

## 许可证

当前仓库中未提供 `LICENSE` 文件。如需开源发布，建议后续补充明确许可证说明。
