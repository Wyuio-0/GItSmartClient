#include "deco_bg.h"
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRadialGradient>
#include <QResizeEvent>

DecoBg::DecoBg(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    hide();
}

void DecoBg::attachTo(QWidget *page)
{
    setParent(page);
    setGeometry(page->rect());
    lower();
    show();
    page->installEventFilter(this);
}

bool DecoBg::eventFilter(QObject *obj, QEvent *ev)
{
    if (ev->type() == QEvent::Resize) {
        auto *re = static_cast<QResizeEvent *>(ev);
        setGeometry(0, 0, re->size().width(), re->size().height());
    }
    return QWidget::eventFilter(obj, ev);
}

void DecoBg::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    const int w = width();
    const int h = height();

    // 背景填充跟随系统窗口色（深浅主题自适应）
    const QPalette pal = palette();
    const QColor windowColor = pal.color(QPalette::Window);
    painter.setBrush(windowColor);
    painter.drawRect(rect());

    // ---- 浅色空间毛玻璃底：多彩柔和高斯光晕，供半透明卡片透出 ----
    // 用径向渐变模拟高斯模糊的色块（中心浓、边缘化开为透明）。
    struct Blob {
        float cx, cy;      // 中心（相对宽高的比例）
        float radius;      // 半径（相对较短边）
        QColor color;      // 色相（低饱和浅色）
        int alpha;         // 中心透明度
    };
    const int side = qMin(w, h);
    const Blob blobs[] = {
        {0.12f, 0.05f, 0.55f, QColor(0x4f, 0x8a, 0xf0), 46},  // 蓝
        {0.92f, 0.02f, 0.50f, QColor(0x8b, 0x6f, 0xf0), 40},  // 紫
        {0.05f, 0.95f, 0.52f, QColor(0x35, 0xc0, 0xb0), 38},  // 青
        {0.95f, 0.90f, 0.55f, QColor(0xf0, 0x9a, 0xc0), 34},  // 粉
        {0.55f, 0.45f, 0.45f, QColor(0x7a, 0xc0, 0xf0), 26},  // 中央淡蓝
    };
    for (const auto &b : blobs) {
        const QPointF center(w * b.cx, h * b.cy);
        const qreal r = side * b.radius;
        QRadialGradient grad(center, r);
        QColor c0 = b.color; c0.setAlpha(b.alpha);
        QColor c1 = b.color; c1.setAlpha(0);
        grad.setColorAt(0.0, c0);
        grad.setColorAt(1.0, c1);
        painter.setBrush(grad);
        painter.drawEllipse(center, r, r);
    }

    // ---- Git branch silhouette ----
    // Scale to fit the page, keep it subtle
    const float scale = side / 700.0f;
    const float cx = w * 0.55f;
    const float cy = h * 0.50f;

    painter.save();
    painter.translate(cx, cy);
    painter.scale(scale, scale);

    QColor ink = pal.color(QPalette::WindowText); // 跟随系统文字色
    ink.setAlpha(18);                              // 极淡水印效果
    painter.setBrush(ink);
    painter.setPen(QPen(ink, 8));

    // Commit dots
    const QPointF dots[] = {
        {-240, -60}, {-120, -60}, {0, -60},           // top row — main line
        {120, -60}, {240, -60},
        {-120, -60}, {-40, 20}, {40, 90},              // branch diagonal
        {120, -60},                                      // merge point (same as top row)
    };

    constexpr int numDots = 9;
    const float dotR = 16.0f;

    for (int i = 0; i < numDots; ++i) {
        painter.drawEllipse(dots[i], dotR, dotR);
    }

    // Connecting lines
    QPen linePen(ink, 7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(linePen);

    // Main line (top horizontal)
    painter.drawLine(dots[0], dots[4]);

    // Branch line: dots[1](-120,-60) → dots[6](-40,20) → dots[7](40,90)
    {
        QPainterPath branchPath;
        branchPath.moveTo(dots[1]);         // branch point
        branchPath.cubicTo(-100, -20, -60, 50, dots[7].x(), dots[7].y());
        painter.drawPath(branchPath);
    }

    // Merge line: dots[7](40,90) → dots[3](120,-60)
    {
        QPainterPath mergePath;
        mergePath.moveTo(dots[7]);          // bottom node
        mergePath.cubicTo(70, 50, 100, -20, dots[3].x(), dots[3].y());
        painter.drawPath(mergePath);
    }

    // Extra flair: small tag/label off to the side
    painter.setPen(Qt::NoPen);
    QColor tagColor = pal.color(QPalette::Highlight);
    tagColor.setAlpha(35);
    painter.setBrush(tagColor);
    painter.drawRoundedRect(QRectF(260, -30, 70, 40), 10, 10);

    painter.restore();
}
