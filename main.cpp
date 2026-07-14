#include "mainwindow.h"

#include <QApplication>
#include <QFile>
#include <QDir>
#include <QIcon>
#include <QPalette>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 应用程序窗口图标（标题栏 / 任务栏 / Alt+Tab）
    a.setWindowIcon(QIcon(QStringLiteral(":/app.png")));

    // 固定使用 Fusion 风格 + 浅色调色板，保证界面外观与设计稿一致，
    // 不随系统深浅主题变化（diff/冲突高亮等也依赖稳定的浅色底）。
    a.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    {
        QPalette pal;
        pal.setColor(QPalette::Window, QColor(0xf0, 0xf2, 0xf5));
        pal.setColor(QPalette::WindowText, QColor(0x1f, 0x2a, 0x37));
        pal.setColor(QPalette::Base, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::AlternateBase, QColor(0xf5, 0xf7, 0xfa));
        pal.setColor(QPalette::Text, QColor(0x1f, 0x2a, 0x37));
        pal.setColor(QPalette::Button, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::ButtonText, QColor(0x1f, 0x2a, 0x37));
        pal.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xed));
        pal.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::PlaceholderText, QColor(0x9a, 0xa4, 0xb2));
        pal.setColor(QPalette::Mid, QColor(0xd6, 0xdc, 0xe5));
        pal.setColor(QPalette::ToolTipBase, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::ToolTipText, QColor(0x1f, 0x2a, 0x37));
        a.setPalette(pal);
    }

    // 加载样式表
    // 尝试多个路径，适配不同运行环境
    QStringList stylePaths = {
        ":/style.qss",                                  // Qt 资源文件（编译进二进制）
        "style.qss",                                    // 与 exe 同目录
        "../style.qss",                                 // 从 build 目录向上一级
        QApplication::applicationDirPath() + "/style.qss"
    };

    for (const QString &path : stylePaths) {
        QFile styleFile(path);
        if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            a.setStyleSheet(styleFile.readAll());
            styleFile.close();
            break;
        }
    }

    MainWindow w;
    w.show();
    return a.exec();
}
