@echo off
setlocal enabledelayedexpansion

echo ========================================
echo   Unit Test Runner
echo ========================================
echo.

:: ── 路径配置（按需修改） ──────────────────────────────
set QT_DIR=D:\qt\6.11.1\mingw_64
set CMAKE=D:\Qt\Tools\CMake_64\bin\cmake.exe
set MAKE=D:\softwares\tool\mingw\mingw64\bin\mingw32-make.exe
set PRJ_DIR=D:\study notes\shujia\完整版\发布版1
set TEST_DIR=%PRJ_DIR%\test
:: ──────────────────────────────────────────────────────

:: ── 菜单 ──
:menu
cls
echo 请选择要运行的测试：
echo.
echo  1) 全部新测试      ^(提交图谱 + 命令结果 + 冲突解决^)
echo  2) test_semantic_diff        ^(语义分析^)
echo  3) test_conflict_resolver    ^(冲突解析^)
echo  4) test_conversational_git   ^(Git 对话^)
echo  5) test_commit_graph         ^(提交图谱^)
echo  6) test_gitservice_result    ^(命令结果格式化^)
echo  7) test_apply_resolutions    ^(冲突块替换逻辑^)
echo.
echo  Q) 退出
echo.
set /p sel="请输入编号: "

if "%sel%"=="1" set TARGETS=test_commit_graph test_gitservice_result test_apply_resolutions
if "%sel%"=="2" set TARGETS=test_semantic_diff
if "%sel%"=="3" set TARGETS=test_conflict_resolver
if "%sel%"=="4" set TARGETS=test_conversational_git
if "%sel%"=="5" set TARGETS=test_commit_graph
if "%sel%"=="6" set TARGETS=test_gitservice_result
if "%sel%"=="7" set TARGETS=test_apply_resolutions
if /i "%sel%"=="Q" exit /b 0
if "%TARGETS%"=="" goto menu

set TMP_DIR=%TEMP%\sd_test_%RANDOM%
set BLD_DIR=%TMP_DIR%\build

echo.
echo [1/4] 拷贝源文件到临时目录（避免中文路径问题）...
mkdir "%TMP_DIR%" "%BLD_DIR%" 2>nul

:: 测试文件
copy /Y "%TEST_DIR%\test_semantic_diff.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_conflict_resolver.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_conversational_git.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_commit_graph_delegate.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_gitservice_result.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_apply_resolutions.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\git_service_stub.cpp" "%TMP_DIR%\" >nul

:: 源文件
copy /Y "%PRJ_DIR%\semantic_diff.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\semantic_diff.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conflict_resolver.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conflict_resolver.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conversational_git.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conversational_git.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\gitservice.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\gitservice.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\commit_graph_delegate.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\commit_graph_delegate.cpp" "%TMP_DIR%\" >nul
echo        OK

echo [2/4] 生成 CMakeLists.txt...
set F=%TMP_DIR%\CMakeLists.txt
echo cmake_minimum_required(VERSION 3.16) > "%F%"
echo project(SemanticDiffTests LANGUAGES CXX) >> "%F%"
echo set(CMAKE_CXX_STANDARD 17) >> "%F%"
echo set(CMAKE_CXX_STANDARD_REQUIRED ON) >> "%F%"
echo set(CMAKE_AUTOMOC ON) >> "%F%"
echo find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Test Widgets) >> "%F%"
echo find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test Widgets) >> "%F%"

echo add_executable(test_semantic_diff test_semantic_diff.cpp semantic_diff.cpp) >> "%F%"
echo target_include_directories(test_semantic_diff PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_semantic_diff PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"

echo add_executable(test_conflict_resolver test_conflict_resolver.cpp conflict_resolver.cpp git_service_stub.cpp) >> "%F%"
echo target_include_directories(test_conflict_resolver PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_conflict_resolver PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"

echo add_executable(test_conversational_git test_conversational_git.cpp conversational_git.cpp git_service_stub.cpp) >> "%F%"
echo target_include_directories(test_conversational_git PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_conversational_git PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"

echo add_executable(test_commit_graph test_commit_graph_delegate.cpp commit_graph_delegate.cpp) >> "%F%"
echo target_include_directories(test_commit_graph PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_commit_graph PRIVATE Qt${QT_VERSION_MAJOR}::Test Qt${QT_VERSION_MAJOR}::Widgets) >> "%F%"

echo add_executable(test_gitservice_result test_gitservice_result.cpp gitservice.cpp) >> "%F%"
echo target_include_directories(test_gitservice_result PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_gitservice_result PRIVATE Qt${QT_VERSION_MAJOR}::Test Qt${QT_VERSION_MAJOR}::Core) >> "%F%"

echo add_executable(test_apply_resolutions test_apply_resolutions.cpp conflict_resolver.cpp git_service_stub.cpp) >> "%F%"
echo target_include_directories(test_apply_resolutions PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_apply_resolutions PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"
echo        OK

echo [3/4] 配置与编译...
"%CMAKE%" -S "%TMP_DIR%" -B "%BLD_DIR%" -DCMAKE_PREFIX_PATH=%QT_DIR% -G "MinGW Makefiles"
if %ERRORLEVEL% neq 0 ( echo 编译配置失败 & pause & exit /b 1 )

cd /d "%BLD_DIR%"
"%MAKE%" -j4 %TARGETS%
if %ERRORLEVEL% neq 0 ( echo 编译失败 & pause & exit /b 1 )
echo        OK

echo [4/4] 运行测试...

cd /d "%BLD_DIR%"

set PATH=%QT_DIR%\bin;%PATH%
set QT_PLUGIN_PATH=%QT_DIR%\plugins
set QT_QPA_PLATFORM=offscreen

for %%T in (%TARGETS%) do (
    echo.
    echo ===== %%T =====
    "%%T.exe" -o "result_%%T.txt,txt"
    if exist "result_%%T.txt" type "result_%%T.txt"
)

echo.
echo ========================================
echo   全部完成！
echo ========================================

:: 清理
rd /s /q "%TMP_DIR%" 2>nul
pause
