@echo off
REM ============================================================
REM  Windows 打包脚本 (Jenkins Windows 节点上执行)
REM  用法: package_windows.bat <版本号>
REM  产出: installer_output\GitUIClient-Setup-<版本号>.exe
REM
REM  路径可用环境变量覆盖(在 Jenkins 节点环境里设):
REM    QT_DIR      默认 D:\Qt\6.11.1\mingw_64
REM    MINGW_DIR   默认 D:\Qt\Tools\mingw1310_64
REM    CMAKE_DIR   默认 D:\Qt\Tools\CMake_64\bin
REM    NINJA_DIR   默认 D:\Qt\Tools\Ninja
REM    ISCC        默认 C:\Users\Wyuio\AppData\Local\Programs\Inno Setup 6\ISCC.exe
REM ============================================================
setlocal enabledelayedexpansion

set "APP_VERSION=%~1"
if "%APP_VERSION%"=="" set "APP_VERSION=1.0.0"

if not defined QT_DIR    set "QT_DIR=D:\Qt\6.11.1\mingw_64"
if not defined MINGW_DIR set "MINGW_DIR=D:\Qt\Tools\mingw1310_64"
if not defined CMAKE_DIR set "CMAKE_DIR=D:\Qt\Tools\CMake_64\bin"
if not defined NINJA_DIR set "NINJA_DIR=D:\Qt\Tools\Ninja"
if not defined ISCC      set "ISCC=C:\Users\Wyuio\AppData\Local\Programs\Inno Setup 6\ISCC.exe"

set "PATH=%QT_DIR%\bin;%MINGW_DIR%\bin;%CMAKE_DIR%;%NINJA_DIR%;%PATH%"

echo [1/5] 工具链检查...
where cmake  || (echo 找不到 cmake  & exit /b 1)
where ninja  || (echo 找不到 ninja  & exit /b 1)
where g++    || (echo 找不到 g++    & exit /b 1)
where windeployqt || (echo 找不到 windeployqt & exit /b 1)
if not exist "%ISCC%" (echo 找不到 Inno Setup: %ISCC% & exit /b 1)

echo [2/5] CMake 配置 + 编译 (Release, 输出到 build-win)...
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_PREFIX_PATH="%QT_DIR%" || exit /b 1
cmake --build build-win --parallel || exit /b 1

REM CMake 工程名是 7 -> 产出 7.exe; 安装包脚本要 gitclient.exe
set "BUILT_EXE=build-win\7.exe"
if not exist "%BUILT_EXE%" (echo 未找到编译产物 %BUILT_EXE% & exit /b 1)

REM 命令行辅助程序 gitsmart-cli.exe，与 GUI 一起打进安装包
set "BUILT_CLI=build-win\gitsmart-cli.exe"
if not exist "%BUILT_CLI%" (echo 未找到编译产物 %BUILT_CLI% & exit /b 1)

echo [3/5] 准备 dist 目录...
if exist dist rmdir /s /q dist
mkdir dist
copy /y "%BUILT_EXE%" "dist\gitclient.exe" >nul || exit /b 1
copy /y "%BUILT_CLI%" "dist\gitsmart-cli.exe" >nul || exit /b 1

echo [4/5] windeployqt 收集 Qt 运行时 + MinGW 运行时...
windeployqt --release --compiler-runtime --no-translations "dist\gitclient.exe" || exit /b 1
REM CLI 依赖的 Qt Core/Network DLL 是 GUI 的子集，通常已被上面收集；
REM 显式再跑一次，确保将来 GUI 依赖变化时 CLI 仍自带完整运行时。
windeployqt --release --no-translations "dist\gitsmart-cli.exe" || exit /b 1

echo [5/5] Inno Setup 打包 (版本 %APP_VERSION%)...
"%ISCC%" /DMyAppVersion=%APP_VERSION% installer.iss || exit /b 1

echo.
echo 完成: installer_output\GitUIClient-Setup-%APP_VERSION%.exe
endlocal
