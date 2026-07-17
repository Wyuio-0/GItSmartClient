@echo off
REM ============================================================
REM  发布安装包到本机 Web 根目录 (供下载页 + 内网穿透使用)
REM  用法: publish_web.bat <版本号> <安装包路径>
REM  可用环境变量覆盖:
REM    WEB_ROOT   Web 根目录, 默认 D:\GitUIClient-Web
REM    SRC_URL    页面"源码仓库"链接 (可空)
REM  产出:
REM    %WEB_ROOT%\index.html
REM    %WEB_ROOT%\app.png
REM    %WEB_ROOT%\downloads\GitUIClient-Setup-<版本>.exe
REM    %WEB_ROOT%\latest.json
REM ============================================================
setlocal enabledelayedexpansion
set "APP_VERSION=%~1"
set "PKG_FILE=%~2"
if "%APP_VERSION%"=="" (echo 缺少版本号 & exit /b 1)
if not exist "%PKG_FILE%" (echo 找不到安装包 %PKG_FILE% & exit /b 1)
if not defined WEB_ROOT set "WEB_ROOT=D:\GitUIClient-Web"

set "FILENAME=GitUIClient-Setup-%APP_VERSION%.exe"
set "DL_DIR=%WEB_ROOT%\downloads"

echo [1/4] 准备 Web 目录 %WEB_ROOT% ...
if not exist "%WEB_ROOT%" mkdir "%WEB_ROOT%" || exit /b 1
if not exist "%DL_DIR%" mkdir "%DL_DIR%" || exit /b 1

echo [2/4] 复制页面资源...
REM %~dp0 = ci\ 目录; 上一级是仓库根
copy /y "%~dp0..\web\index.html" "%WEB_ROOT%\index.html" >nul || exit /b 1
copy /y "%~dp0..\app.png"        "%WEB_ROOT%\app.png"     >nul
copy /y "%~dp0..\app.ico"        "%WEB_ROOT%\favicon.ico" >nul

echo [3/4] 复制安装包到 downloads\ ...
copy /y "%PKG_FILE%" "%DL_DIR%\%FILENAME%" >nul || exit /b 1

echo [4/4] 生成 latest.json ...
call :genjson || exit /b 1
echo.
echo 发布完成: %WEB_ROOT%\latest.json  ->  downloads/%FILENAME%
endlocal
goto :eof

REM ---- 用 PowerShell 计算大小/日期并安全写出 JSON ----
:genjson
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$f = Join-Path '%DL_DIR%' '%FILENAME%';" ^
  "$size = (Get-Item $f).Length;" ^
  "$date = (Get-Date).ToString('yyyy-MM-dd');" ^
  "$notes = 'Jenkins build %BUILD_NUMBER% 自动构建发布。';" ^
  "$obj = [ordered]@{ version='%APP_VERSION%'; file='downloads/%FILENAME%'; size=$size; date=$date; notes=$notes; source=$env:SRC_URL };" ^
  "($obj | ConvertTo-Json -Compress) | Set-Content -Path (Join-Path '%WEB_ROOT%' 'latest.json') -Encoding UTF8"
exit /b %ERRORLEVEL%
