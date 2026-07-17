@echo off
setlocal
set BLD=%TEMP%\sd_test
set QT=D:\Qt\6.11.1\mingw_64

mkdir "%BLD%" 2>nul

echo [1/3] Configuring...
D:\Qt\Tools\CMake_64\bin\cmake.exe -S "%~dp0." -B "%BLD%" -DCMAKE_PREFIX_PATH=%QT% -G Ninja
if errorlevel 1 goto err

echo [2/3] Building...
D:\Qt\Tools\CMake_64\bin\cmake.exe --build "%BLD%" --target test_ai_helper
if errorlevel 1 goto err

echo [3/3] Running...
set PATH=%QT%\bin;%PATH%
set QT_QPA_PLATFORM=offscreen
"%BLD%\test_ai_helper.exe"

echo.
echo All passed.
goto end

:err
echo FAILED.
pause
exit /b 1

:end
rd /s /q "%BLD%" 2>nul
pause
