#include "mainwindow.h"

#include <QApplication>
#include <QFile>
#include <QDir>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 加载涂鸦风格样式表
    // 尝试多个路径，适配不同运行环境
    QStringList stylePaths = {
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
