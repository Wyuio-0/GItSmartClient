cmake_minimum_required(VERSION 3.16)

project(7 VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Widgets Network)

set(PROJECT_SOURCES
        main.cpp
        mainwindow.cpp
        mainwindow.h
        mainwindow.ui
        ai_helper.cpp
        ai_helper.h
        ai_settings_dialog.cpp
        ai_settings_dialog.h
        ai_settings_dialog.ui
        branch_dialog.cpp
        branch_dialog.h
        branch_dialog.ui
        clone_dialog.cpp
        clone_dialog.h
        clone_dialog.ui
        deco_bg.cpp
        deco_bg.h
        git_setup_dialog.cpp
        git_setup_dialog.h
        gitservice.cpp
        gitservice.h
        help_dialog.cpp
        help_dialog.h
        help_dialog.ui
        lightbutton.cpp
        lightbutton.h
        merge_dialog.cpp
        merge_dialog.h
        merge_dialog.ui
        navbutton.cpp
        navbutton.h
        background_dialog.cpp
        background_dialog.h
        remote_dialog.cpp
        remote_dialog.h
        remote_dialog.ui
        remote_branch_dialog.cpp
        remote_branch_dialog.h
        remote_branch_dialog.ui
        commit_graph_delegate.cpp
        commit_graph_delegate.h
        conflict_resolve_dialog.cpp
        conflict_resolve_dialog.h
        conflict_resolver.cpp
        conflict_resolver.h
        conversational_git.cpp
        conversational_git.h
        conversational_git_dialog.cpp
        conversational_git_dialog.h
        semantic_diff.cpp
        semantic_diff.h
        semantic_diff_dialog.cpp
        semantic_diff_dialog.h
        resources.qrc
)

# Windows 应用程序图标：将 app.ico 嵌入可执行文件，
# 使任务栏、资源管理器及安装后的快捷方式显示自定义图标。
if(WIN32)
    list(APPEND PROJECT_SOURCES app.rc)
endif()

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(7
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET 7 APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(7 SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(7
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(7 PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)

# Windows DPAPI 用于 API Key 加密存储
if(WIN32)
    target_link_libraries(7 PRIVATE crypt32)
endif()

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.7)
endif()
set_target_properties(7 PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS 7
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(7)
endif()

# ════════════════════════════════════════════════════════════════════════
#  gitsmart-cli — 命令行辅助接口（控制台程序）
#
#  复用 GUI 的核心模块（AI / 语义 Diff / Git 服务），仅依赖 Qt Core + Network，
#  不链接 Widgets，便于集成到脚本或 Git Hook。
# ════════════════════════════════════════════════════════════════════════
set(CLI_SOURCES
        cli/cli_main.cpp
        ai_helper.cpp
        ai_helper.h
        semantic_diff.cpp
        semantic_diff.h
        gitservice.cpp
        gitservice.h
)

add_executable(gitsmart-cli ${CLI_SOURCES})
target_include_directories(gitsmart-cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gitsmart-cli PRIVATE
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Network)

if(WIN32)
    target_link_libraries(gitsmart-cli PRIVATE crypt32)
endif()
# 明确为控制台程序（非 WIN32 GUI），确保 stdout/stderr 可用。
set_target_properties(gitsmart-cli PROPERTIES WIN32_EXECUTABLE FALSE)

install(TARGETS gitsmart-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
