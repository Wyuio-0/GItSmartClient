@echo off
REM ============================================================
REM  发布安装包到 GitLab Releases
REM  用法: publish_gitlab_release.bat <版本号> <安装包路径>
REM  依赖环境变量:
REM    GITLAB_TOKEN  GitLab access token (Jenkins 凭据注入, 需 api 权限)
REM    GITLAB_HOST   默认 csgitlab.whu.edu.cn
REM    PROJECT_ID    项目路径(URL编码)或数字ID
REM ============================================================
setlocal
set "APP_VERSION=%~1"
set "PKG_FILE=%~2"
if "%APP_VERSION%"=="" (echo 缺少版本号 & exit /b 1)
if not exist "%PKG_FILE%" (echo 找不到安装包 %PKG_FILE% & exit /b 1)
if not defined GITLAB_TOKEN (echo 未设置 GITLAB_TOKEN & exit /b 1)
if not defined GITLAB_HOST set "GITLAB_HOST=csgitlab.whu.edu.cn"
if not defined PROJECT_ID set "PROJECT_ID=2025-2026-3-devops%%2F2025-se-06-git%%2Fgit_ui_final"

set "API=http://%GITLAB_HOST%/api/v4/projects/%PROJECT_ID%"
set "TAG=v%APP_VERSION%"
set "FILENAME=GitUIClient-Setup-%APP_VERSION%.exe"
set "PKG_URL=%API%/packages/generic/git-ui-client/%APP_VERSION%/%FILENAME%"

echo [1/2] 上传安装包到通用包仓库...
curl -sf --header "PRIVATE-TOKEN: %GITLAB_TOKEN%" ^
     --upload-file "%PKG_FILE%" "%PKG_URL%" || (echo 上传失败 & exit /b 1)

echo.
echo [2/2] 创建 Release %TAG% ...
curl -sf --request POST --header "PRIVATE-TOKEN: %GITLAB_TOKEN%" ^
     --data "name=Git UI Client %APP_VERSION%" ^
     --data "tag_name=%TAG%" ^
     --data "ref=%GIT_COMMIT%" ^
     --data "description=自动构建发布 (Jenkins build %BUILD_NUMBER%)" ^
     --data "assets[links][][name]=%FILENAME%" ^
     --data "assets[links][][url]=%PKG_URL%" ^
     "%API%/releases" || (echo 创建 Release 失败 & exit /b 1)

echo.
echo 发布完成: %TAG%
endlocal