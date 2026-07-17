
QT       += core gui network

# Windows DPAPI 用于 API Key 加密存储
win32: LIBS += -lcrypt32

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# 应用程序图标（Windows 可执行文件 / 任务栏 / 资源管理器）
win32: RC_ICONS = app.ico

RESOURCES += \
    resources.qrc

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    ai_helper.cpp \
    ai_settings_dialog.cpp \
    branch_dialog.cpp \
    clone_dialog.cpp \
    commit_graph_delegate.cpp \
    conflict_resolve_dialog.cpp \
    conflict_resolver.cpp \
    conversational_git.cpp \
    conversational_git_dialog.cpp \
    deco_bg.cpp \
    git_setup_dialog.cpp \
    gitservice.cpp \
    help_dialog.cpp \
    lightbutton.cpp \
    main.cpp \
    mainwindow.cpp \
    merge_dialog.cpp \
    navbutton.cpp \
    background_dialog.cpp \
    remote_dialog.cpp \
    remote_branch_dialog.cpp \
    semantic_diff.cpp \
    semantic_diff_dialog.cpp

HEADERS += \
    ai_helper.h \
    ai_settings_dialog.h \
    branch_dialog.h \
    clone_dialog.h \
    commit_graph_delegate.h \
    conflict_resolve_dialog.h \
    conflict_resolver.h \
    conversational_git.h \
    conversational_git_dialog.h \
    deco_bg.h \
    git_setup_dialog.h \
    gitservice.h \
    help_dialog.h \
    lightbutton.h \
    mainwindow.h \
    merge_dialog.h \
    navbutton.h \
    background_dialog.h \
    remote_dialog.h \
    remote_branch_dialog.h \
    semantic_diff.h \
    semantic_diff_dialog.h

FORMS += \
    ai_settings_dialog.ui \
    branch_dialog.ui \
    clone_dialog.ui \
    help_dialog.ui \
    mainwindow.ui \
    merge_dialog.ui \
    remote_dialog.ui \
    remote_branch_dialog.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
