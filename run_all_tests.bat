@echo off
setlocal
set BLD=%TEMP%\sd_test_all
set QT=D:\Qt\6.11.1\mingw_64

mkdir "%BLD%" 2>nul

echo [1/3] Configuring...
D:\Qt\Tools\CMake_64\bin\cmake.exe -S "%~dp0test" -B "%BLD%" -DCMAKE_PREFIX_PATH=%QT% -G Ninja
if errorlevel 1 goto err

echo [2/3] Building...
D:\Qt\Tools\CMake_64\bin\cmake.exe --build "%BLD%" --parallel
if errorlevel 1 goto err

echo [3/3] Running...
set PATH=%QT%\bin;%PATH%
set QT_QPA_PLATFORM=offscreen

for %%T in (
    test_ai_helper
    test_semantic_diff
    test_conflict_resolver
    test_conversational_git
    test_gitservice_parse
    test_commit_graph
    test_gitservice_result
    test_apply_resolutions
) do (
    if exist "%BLD%\%%T.exe" (
        echo.
        echo ===== %%T =====
        "%BLD%\%%T.exe" -o "%BLD%\%%T.txt,txt"
        type "%BLD%\%%T.txt"
    )
)

echo.
echo All tests completed.
rd /s /q "%BLD%" 2>nul
pause
exit /b 0

:err
echo FAILED.
pause
exit /b 1
