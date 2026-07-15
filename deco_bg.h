#ifndef DECO_BG_H
#define DECO_BG_H

#include <QPixmap>
#include <QString>
#include <QVector>
#include <QWidget>

QT_BEGIN_NAMESPACE
class QPainter;
QT_END_NAMESPACE

class DecoBg : public QWidget
{
    Q_OBJECT
public:
    explicit DecoBg(QWidget *parent = nullptr);
    ~DecoBg() override;

    // 自定义背景的填充方式（参考 VSCode background 扩展）。
    enum class FitMode { Cover, Contain, Tile };

    void attachTo(QWidget *page);

    // 从 QSettings 读取背景配置并刷新所有实例（图片路径 / 不透明度 / 填充方式）。
    static void reloadAll();
    // 将配置写入 QSettings（imagePath 为空表示恢复默认装饰背景）。
    static void saveConfig(const QString &imagePath, qreal opacity, FitMode fit);
    static QString configImagePath();
    static qreal configOpacity();
    static FitMode configFit();

protected:
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void loadConfig();
    void paintDecoration(QPainter &p);   // 原内置装饰背景

    QString m_imagePath;
    QPixmap m_image;
    qreal m_opacity = 1.0;
    FitMode m_fit = FitMode::Cover;

    static QVector<DecoBg *> s_instances;
};

#endif // DECO_BG_H
