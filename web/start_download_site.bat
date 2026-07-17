@echo off
chcp 65001 >nul
setlocal
REM ============================================================
REM  一键启动下载页服务 (开机后双击本文件即可)
REM  会打开两个窗口:
REM    1) 静态文件服务器 (serve.py, 端口 8090)
REM    2) Cloudflare 隧道 (对外公网地址)
REM  关掉任一窗口 = 停掉对应服务。
REM ============================================================
set "SERVE_PY=C:\Users\Wyuio\Desktop\GitSmartClient\git_ui_final\web\serve.py"
set "WEB_ROOT=D:\GitUIClient-Web"
set "PORT=8090"
set "CLOUDFLARED=D:\cloudflared\cloudflared.exe"

echo 正在启动下载页服务...
echo.

REM --- 启动前自检 ---
where python >nul 2>&1
if errorlevel 1 (
    echo [错误] 找不到 python, 请先安装 Python 并加入 PATH。
    goto :end
)
if not exist "%SERVE_PY%" (
    echo [错误] 找不到服务器脚本: %SERVE_PY%
    goto :end
)
if not exist "%CLOUDFLARED%" (
    echo [错误] 找不到 cloudflared: %CLOUDFLARED%
    goto :end
)

REM 1) 静态服务器 (新窗口)
start "下载页-服务器(勿关)" cmd /k chcp 65001 ^& python "%SERVE_PY%" %PORT% "%WEB_ROOT%"

REM 稍等服务器起来再连隧道
timeout /t 3 /nobreak >nul

REM 2) Cloudflare 隧道 (新窗口; 公网地址会打印在这个窗口里)
start "下载页-公网隧道(勿关)" cmd /k "%CLOUDFLARED%" tunnel --url http://localhost:%PORT%

echo.
echo 两个窗口已打开:
echo   - "下载页-服务器"   托管 %WEB_ROOT%
echo   - "下载页-公网隧道"  里会打印 https://xxxx.trycloudflare.com 地址
echo.
echo 把隧道窗口里的那个 https 地址发给别人即可下载。
echo 用完不想开时, 直接关掉这两个窗口。

:end
echo.
pause
