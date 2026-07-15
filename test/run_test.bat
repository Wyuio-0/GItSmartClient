@echo off
setlocal enabledelayedexpansion

echo ========================================
echo   Unit Test Runner
echo ========================================
echo.

set TMP_DIR=%TEMP%\sd_test_%RANDOM%
set BLD_DIR=%TMP_DIR%\build
set QT_DIR=D:\qt\6.11.1\llvm-mingw_64
set CMAKE=D:\Qt\Tools\CMake_64\bin\cmake.exe
set MAKE=D:\softwares\tool\mingw\mingw64\bin\mingw32-make.exe

REM === CHANGE THIS to your project's paths ===
set PRJ_DIR=D:\study notes\shujia\完整版\合并回来5.4
set TEST_DIR=%PRJ_DIR%\test

echo [1/4] Copying source files to temp dir...
mkdir "%TMP_DIR%" "%BLD_DIR%" 2>nul

copy /Y "%TEST_DIR%\test_semantic_diff.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_conflict_resolver.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\test_conversational_git.cpp" "%TMP_DIR%\" >nul
copy /Y "%TEST_DIR%\git_service_stub.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\semantic_diff.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\semantic_diff.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conflict_resolver.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conflict_resolver.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conversational_git.h" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\conversational_git.cpp" "%TMP_DIR%\" >nul
copy /Y "%PRJ_DIR%\gitservice.h" "%TMP_DIR%\" >nul
echo        OK

echo [2/4] Generating CMakeLists.txt...
set F=%TMP_DIR%\CMakeLists.txt
echo cmake_minimum_required(VERSION 3.16) > "%F%"
echo project(SemanticDiffTests LANGUAGES CXX) >> "%F%"
echo set(CMAKE_CXX_STANDARD 17) >> "%F%"
echo set(CMAKE_CXX_STANDARD_REQUIRED ON) >> "%F%"
echo set(CMAKE_AUTOMOC ON) >> "%F%"
echo find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Test) >> "%F%"
echo find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test) >> "%F%"
echo add_executable(test_conversational_git test_conversational_git.cpp conversational_git.cpp git_service_stub.cpp) >> "%F%"
echo target_include_directories(test_conversational_git PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_conversational_git PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"

echo add_executable(test_semantic_diff test_semantic_diff.cpp semantic_diff.cpp) >> "%F%"
echo target_include_directories(test_semantic_diff PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_semantic_diff PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"
echo add_executable(test_conflict_resolver test_conflict_resolver.cpp conflict_resolver.cpp git_service_stub.cpp) >> "%F%"
echo target_include_directories(test_conflict_resolver PRIVATE "%TMP_DIR:\=/%") >> "%F%"
echo target_link_libraries(test_conflict_resolver PRIVATE Qt${QT_VERSION_MAJOR}::Test) >> "%F%"
echo        OK

echo [3/4] Configuring and building...
"%CMAKE%" -S "%TMP_DIR%" -B "%BLD_DIR%" -DCMAKE_PREFIX_PATH=%QT_DIR% -G "MinGW Makefiles"
if %ERRORLEVEL% neq 0 ( echo FAILED at cmake config & pause & exit /b 1 )

cd /d "%BLD_DIR%"
"%MAKE%" -j4
if %ERRORLEVEL% neq 0 ( echo FAILED at build & pause & exit /b 1 )
echo        OK

echo [4/4] Running tests...
copy /Y "%QT_DIR%\bin\Qt6Test.dll" "%BLD_DIR%\" >nul 2>&1
copy /Y "%QT_DIR%\bin\Qt6Core.dll" "%BLD_DIR%\" >nul 2>&1
copy /Y "%QT_DIR%\bin\libc++.dll" "%BLD_DIR%\" >nul 2>&1
copy /Y "%QT_DIR%\bin\libunwind.dll" "%BLD_DIR%\" >nul 2>&1

cd /d "%BLD_DIR%"

echo.
echo ===== Test: SemanticDiff =====
"%BLD_DIR%\test_semantic_diff.exe" -o "result_sd.txt,txt"
type "%BLD_DIR%\result_sd.txt"

echo.
echo ===== Test: ConflictResolver =====
"%BLD_DIR%\test_conflict_resolver.exe" -o "result_cr.txt,txt"
type "%BLD_DIR%\result_cr.txt"

echo.
echo ===== Test: ConversationalGit =====
"%BLD_DIR%\test_conversational_git.exe" -o "result_cg.txt,txt"
type "%BLD_DIR%\result_cg.txt"
echo.

echo ========================================
echo   DONE!
echo ========================================

rd /s /q "%TMP_DIR%" 2>nul
pause
