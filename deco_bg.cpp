#include "deco_bg.h"
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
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

    // ---- 柔和角落光晕：由系统高亮色淡淡透出 ----
    QColor accent = pal.color(QPalette::Highlight);
    const auto glow = [&accent](int alpha) {
        QColor c = accent;
        c.setAlpha(alpha);
        return c;
    };
    struct Corner {
        int cx, cy, rx, ry;
        float rot;
        QColor color;
    };
    const Corner corners[] = {
        {-30, -20, 260, 180, -10.0f, glow(22)},
        {w - 100, -15, 240, 170, 12.0f,  glow(16)},
        {-40, h - 150, 220, 160, 8.0f,   glow(18)},
        {w - 90, h - 160, 250, 180, -14.0f, glow(14)},
    };
    for (const auto &c : corners) {
        painter.save();
        painter.translate(c.cx + c.rx / 2, c.cy + c.ry / 2);
        painter.rotate(c.rot);
        painter.setBrush(c.color);
        painter.drawEllipse(QPointF(0, 0), c.rx, c.ry);
        painter.restore();
    }

    // ---- Git branch silhouette ----
    // Scale to fit the page, keep it subtle
    const int side = qMin(w, h);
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
    painter.setBrush(glow(35));
    painter.drawRoundedRect(QRectF(260, -30, 70, 40), 10, 10);

    painter.restore();
}
