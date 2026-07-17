#include "commit_graph_delegate.h"

#include <QPainter>
#include <QPainterPath>
#include <QApplication>
#include <QFontMetrics>
#include <QHash>

// ── 布局常量 ──
static constexpr int kLaneWidth = 18;   // 每条泳道宽度
static constexpr int kLeftPad   = 12;   // 图谱左侧留白
static constexpr int kNodeR     = 4;    // 节点半径
static constexpr int kGap       = 10;   // 图谱与文本之间留白

// 泳道调色板：与项目工具条配色协调的一组明快颜色。
QColor CommitGraphDelegate::laneColor(int index)
{
    static const QColor palette[] = {
        QColor("#2f6fed"), QColor("#16a34a"), QColor("#ea580c"),
        QColor("#9333ea"), QColor("#0891b2"), QColor("#db2777"),
        QColor("#d97706"), QColor("#0d9488"), QColor("#7c3aed"),
        QColor("#dc2626")
    };
    const int n = int(sizeof(palette) / sizeof(palette[0]));
    if (index < 0) index = 0;
    return palette[index % n];
}

CommitGraphDelegate::CommitGraphDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

// 在泳道数组中查找第一个空闲列，没有则返回 -1。
static int firstFreeLane(const QVector<QString> &laneHash)
{
    for (int i = 0; i < laneHash.size(); ++i) {
        if (laneHash[i].isEmpty()) {
            return i;
        }
    }
    return -1;
}

// 分配一条泳道（复用空闲列或追加新列），返回列号。
static int allocLane(QVector<QString> &laneHash, QVector<int> &laneCol)
{
    int c = firstFreeLane(laneHash);
    if (c < 0) {
        laneHash.append(QString());
        laneCol.append(0);
        c = laneHash.size() - 1;
    }
    return c;
}

QVector<RowGraph> CommitGraphDelegate::buildGraph(
    const QVector<GitService::CommitInfo> &commits, int *maxColumns)
{
    QVector<RowGraph> rows;
    rows.reserve(commits.size());

    QVector<QString> laneHash;  // 每条泳道当前等待到达的提交 hash
    QVector<int> laneCol;       // 每条泳道的颜色索引
    int nextColor = 0;
    int maxCol = 1;

    for (const auto &commit : commits) {
        RowGraph row;
        const QVector<QString> topLanes = laneHash;  // 进入本行时的泳道快照

        // 1) 找到所有等待本提交的泳道（入边）。
        QVector<int> incoming;
        for (int c = 0; c < topLanes.size(); ++c) {
            if (topLanes[c] == commit.hash) {
                incoming.append(c);
            }
        }

        // 2) 确定节点所在列与颜色。
        int nodeCol;
        int nodeColor;
        if (incoming.isEmpty()) {
            nodeCol = allocLane(laneHash, laneCol);  // 分支尖端
            nodeColor = nextColor++;
            laneCol[nodeCol] = nodeColor;
        } else {
            nodeCol = incoming.first();
            for (int c : incoming) nodeCol = qMin(nodeCol, c);
            nodeColor = laneCol[nodeCol];
        }
        row.nodeColumn = nodeCol;
        row.nodeColorIndex = nodeColor;

        // 3) 入边：每条 incoming 泳道从顶部汇入节点中点。
        for (int c : incoming) {
            row.edges.append({c, nodeCol, laneCol[c], true, false});
        }
        for (int c : incoming) {
            laneHash[c] = QString();  // 释放已汇入的泳道
        }

        // 4) 出边：为每个父提交分配去向。
        bool firstParentPlaced = false;
        for (const QString &p : commit.parents) {
            int existing = -1;
            for (int c = 0; c < laneHash.size(); ++c) {
                if (laneHash[c] == p) { existing = c; break; }
            }
            if (existing >= 0) {
                // 汇入一条已存在的泳道（合并）。
                row.edges.append({nodeCol, existing, laneCol[existing], false, true});
            } else if (!firstParentPlaced) {
                laneHash[nodeCol] = p;
                laneCol[nodeCol] = nodeColor;
                row.edges.append({nodeCol, nodeCol, nodeColor, false, true});
                firstParentPlaced = true;
            } else {
                int nc = allocLane(laneHash, laneCol);
                int col = nextColor++;
                laneHash[nc] = p;
                laneCol[nc] = col;
                row.edges.append({nodeCol, nc, col, false, true});
            }
        }

        // 5) 直通泳道：与本节点无关、上下均存在的泳道，画整段竖线。
        for (int c = 0; c < topLanes.size(); ++c) {
            if (topLanes[c].isEmpty() || incoming.contains(c)) {
                continue;
            }
            row.edges.append({c, c, laneCol[c], true, true});
        }

        // 6) 统计最大列数以对齐文本。
        for (const GraphEdge &e : row.edges) {
            maxCol = qMax(maxCol, qMax(e.fromColumn, e.toColumn) + 1);
        }
        maxCol = qMax(maxCol, nodeCol + 1);
        maxCol = qMax(maxCol, laneHash.size());

        rows.append(row);
    }

    if (maxColumns != nullptr) {
        *maxColumns = maxCol;
    }
    return rows;
}

// 列号 -> x 像素坐标（相对于绘制区域左边）。
static int columnX(int leftEdge, int column)
{
    return leftEdge + kLeftPad + column * kLaneWidth + kLaneWidth / 2;
}

// 绘制一条泳道线段（可为竖线或平滑的贝塞尔曲线）。
static void drawEdge(QPainter *p, const QRect &rect, const GraphEdge &e)
{
    const int x1 = columnX(rect.left(), e.fromColumn);
    const int x2 = columnX(rect.left(), e.toColumn);
    const int yTop = rect.top();
    const int yMid = rect.center().y();
    const int yBot = rect.bottom() + 1;

    const int y1 = e.fromTop ? yTop : yMid;
    const int y2 = e.toBottom ? yBot : yMid;

    QPen pen(CommitGraphDelegate::laneColor(e.colorIndex));
    pen.setWidth(2);
    pen.setCapStyle(Qt::RoundCap);
    p->setPen(pen);

    if (x1 == x2) {
        p->drawLine(x1, y1, x2, y2);
    } else {
        QPainterPath path;
        path.moveTo(x1, y1);
        const qreal cy = (y1 + y2) / 2.0;
        path.cubicTo(x1, cy, x2, cy, x2, y2);
        p->drawPath(path);
    }
}

// 将 git 的 %D 引用字符串解析为结构化标签。
QVector<RefBadge> CommitGraphDelegate::parseRefs(const QStringList &refs)
{
    QVector<RefBadge> badges;
    for (const QString &raw : refs) {
        QString ref = raw.trimmed();
        if (ref.isEmpty()) {
            continue;
        }
        RefBadge b;
        if (ref.startsWith(QStringLiteral("HEAD -> "))) {
            b.kind = 0;
            b.text = ref.mid(8);  // 当前分支
        } else if (ref == QStringLiteral("HEAD")) {
            b.kind = 0;
            b.text = QStringLiteral("HEAD");
        } else if (ref.startsWith(QStringLiteral("tag: "))) {
            b.kind = 3;
            b.text = ref.mid(5);
        } else if (ref.startsWith(QStringLiteral("origin/"))
                   || ref.contains(QLatin1Char('/'))) {
            b.kind = 2;
            b.text = ref;
        } else {
            b.kind = 1;
            b.text = ref;
        }
        badges.append(b);
    }
    return badges;
}

// 引用胶囊的配色：{背景, 前景}。
void CommitGraphDelegate::badgeColors(int kind, QColor *bg, QColor *fg)
{
    switch (kind) {
    case 0: *bg = QColor("#2f6fed"); *fg = QColor("#ffffff"); break; // HEAD/当前分支
    case 1: *bg = QColor("#e5edfd"); *fg = QColor("#2f6fed"); break; // 本地分支
    case 2: *bg = QColor("#e8f5ec"); *fg = QColor("#16a34a"); break; // 远程分支
    case 3: *bg = QColor("#fdf0e0"); *fg = QColor("#d97706"); break; // 标签
    default: *bg = QColor("#eef1f5"); *fg = QColor("#4b5563"); break;
    }
}

void CommitGraphDelegate::paint(QPainter *painter,
                                const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect rect = option.rect;
    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered = option.state & QStyle::State_MouseOver;

    // 行背景（沿用主题的选中/悬停色）。
    if (selected) {
        painter->fillRect(rect, QColor("#e5edfd"));
    } else if (hovered) {
        painter->fillRect(rect, QColor("#f3f5f9"));
    }

    const RowGraph row = index.data(CommitRole::Graph).value<RowGraph>();

    // 1) 绘制泳道线段。
    for (const GraphEdge &e : row.edges) {
        drawEdge(painter, rect, e);
    }

    // 2) 绘制提交节点（实心圆 + 白色描边）。
    const int nx = columnX(rect.left(), row.nodeColumn);
    const int ny = rect.center().y();
    const QColor nodeCol = laneColor(row.nodeColorIndex);
    painter->setPen(QPen(QColor("#ffffff"), 2));
    painter->setBrush(nodeCol);
    painter->drawEllipse(QPoint(nx, ny), kNodeR, kNodeR);

    // 3) 文本区域起点：图谱宽度之后。
    const int graphW = kLeftPad + m_maxColumns * kLaneWidth;
    int tx = rect.left() + graphW + kGap;
    const int textRight = rect.right() - 10;
    paintTextArea(painter, option, index, tx, textRight);

    painter->restore();
}

void CommitGraphDelegate::paintTextArea(QPainter *painter,
                                        const QStyleOptionViewItem &option,
                                        const QModelIndex &index,
                                        int left, int right) const
{
    const QRect rect = option.rect;
    const int cy = rect.center().y();
    QFont baseFont = option.font;
    QFontMetrics fm(baseFont);

    // ── 右侧：相对日期 + 短 hash（等宽小字，灰色）──
    const QString relDate = index.data(CommitRole::RelDate).toString();
    const QString shortHash = index.data(CommitRole::ShortHash).toString();
    QFont metaFont = baseFont;
    metaFont.setPointSizeF(baseFont.pointSizeF() - 1);
    QFontMetrics mfm(metaFont);

    painter->setFont(metaFont);
    painter->setPen(QColor("#9aa4b2"));
    int cursorRight = right;
    if (!shortHash.isEmpty()) {
        const int w = mfm.horizontalAdvance(shortHash);
        painter->drawText(QRect(cursorRight - w, rect.top(), w, rect.height()),
                          Qt::AlignVCenter | Qt::AlignRight, shortHash);
        cursorRight -= w + 12;
    }
    if (!relDate.isEmpty()) {
        const int w = mfm.horizontalAdvance(relDate);
        painter->setPen(QColor("#6b7280"));
        painter->drawText(QRect(cursorRight - w, rect.top(), w, rect.height()),
                          Qt::AlignVCenter | Qt::AlignRight, relDate);
        cursorRight -= w + 12;
    }

    // ── 左侧：引用胶囊 ──
    const QStringList refs = index.data(CommitRole::Refs).toStringList();
    const QVector<RefBadge> badges = parseRefs(refs);
    QFont badgeFont = metaFont;
    badgeFont.setBold(true);
    QFontMetrics bfm(badgeFont);
    painter->setFont(badgeFont);
    int x = left;
    for (const RefBadge &b : badges) {
        const int tw = bfm.horizontalAdvance(b.text);
        const int bw = tw + 14;
        if (x + bw > cursorRight - 8) {
            break;  // 空间不足则停止绘制标签
        }
        const int bh = bfm.height() + 2;
        QRect pill(x, cy - bh / 2, bw, bh);
        QColor bg, fg;
        badgeColors(b.kind, &bg, &fg);
        painter->setPen(Qt::NoPen);
        painter->setBrush(bg);
        painter->drawRoundedRect(pill, bh / 2.0, bh / 2.0);
        painter->setPen(fg);
        painter->drawText(pill, Qt::AlignCenter, b.text);
        x += bw + 5;
    }

    // ── 中间：提交标题（省略号截断）──
    const QString subject = index.data(CommitRole::Subject).toString();
    const int subjLeft = x + (badges.isEmpty() ? 0 : 3);
    const int subjW = cursorRight - 8 - subjLeft;
    if (subjW > 20) {
        painter->setFont(baseFont);
        const bool sel = option.state & QStyle::State_Selected;
        painter->setPen(sel ? QColor("#1f2a37") : QColor("#1f2a37"));
        const QString elided = fm.elidedText(subject, Qt::ElideRight, subjW);
        painter->drawText(QRect(subjLeft, rect.top(), subjW, rect.height()),
                          Qt::AlignVCenter | Qt::AlignLeft, elided);
    }
}

QSize CommitGraphDelegate::sizeHint(const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    Q_UNUSED(index);
    const int graphW = kLeftPad + m_maxColumns * kLaneWidth;
    QFontMetrics fm(option.font);
    return QSize(graphW + 320, qMax(30, fm.height() + 14));
}
