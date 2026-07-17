# 单元测试

## 测试内容

| 模块 | 测试文件 | 用例数 |
|---|---|---|
| SemanticDiff（语义差异分析） | `test_semantic_diff.cpp` | 9 |
| ConflictResolver（冲突解析器） | `test_conflict_resolver.cpp` | 22 |
| ApplyResolutions（冲突解决方案应用） | `test_apply_resolutions.cpp` | 12 |
| ConversationalGit（Git 对话助手） | `test_conversational_git.cpp` | 12 |
| CommitGraph（提交图谱委托） | `test_commit_graph_delegate.cpp` | 20 |
| GitServiceResult（Git 执行结果） | `test_gitservice_result.cpp` | 6 |
| GitServiceParse（Git 输出解析） | `test_gitservice_parse.cpp` | 32 |
| **合计** | | **113** |

## 环境要求

- Qt 6（5 也可以）
- CMake ≥ 3.16
- 支持 C++17 的编译器（GCC / Clang）

## 构建与运行

```bash
# 进入测试目录
cd test

# 配置 CMake（将 <qt-path> 换成你自己的 Qt 安装目录）
cmake -S . -B build -DCMAKE_PREFIX_PATH=<qt-path>

# 编译
cmake --build build

# 运行所有测试
cd build
ctest

# 或者单独运行
./test_semantic_diff.exe
./test_conflict_resolver.exe
./test_apply_resolutions.exe
./test_conversational_git.exe
./test_commit_graph.exe
./test_gitservice_result.exe
./test_gitservice_parse.exe
```

### DCMAKE_PREFIX_PATH 示例

```
# Windows (MinGW)
cmake -S . -B build -DCMAKE_PREFIX_PATH=D:/Qt/6.11.1/mingw_64

# Windows (MSVC)
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.8.0/msvc2022_64

# macOS
cmake -S . -B build -DCMAKE_PREFIX_PATH=/usr/local/opt/qt@6

# Linux
cmake -S . -B build -DCMAKE_PREFIX_PATH=/usr/lib/qt6
```

## 独立运行（避坑）

由于项目路径包含中文，MinGW 链接器可能报错。如果遇到问题，可将测试文件复制到无中文路径的目录再构建：

```bash
mkdir /tmp/sd_test
cp test_*.cpp ../*.h ../*.cpp /tmp/sd_test/
# 再按上面的步骤构建
```

## 项目文件说明

| 文件 | 说明 |
|---|---|
| `test_*.cpp` | 测试代码 |
| `git_service_stub.cpp` | GitService 桩模块（避免链接真实的 git 调用） |
| `CMakeLists.txt` | CMake 构建配置（7 个可执行目标） |
| `run_test.bat` | Windows 一键运行脚本（本机路径，仅作者可用） |
