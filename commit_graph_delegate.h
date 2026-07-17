#ifndef COMMIT_GRAPH_DELEGATE_H
#define COMMIT_GRAPH_DELEGATE_H

#include <QStyledItemDelegate>
#include <QVector>
#include <QColor>
#include <QString>
#include <QMetaType>

#include "gitservice.h"

// 单行图谱的一条连接线段（在列坐标系中）。
struct GraphEdge {
    int fromColumn;   // 顶部所在列
    int toColumn;     // 底部所在列
    int colorIndex;   // 调色板索引
    bool fromTop;     // true: 起点在行顶部，false: 起点在节点中点
    bool toBottom;    // true: 终点在行底部，false: 终点在节点中点
};

// 一行提交对应的图谱布局数据。
struct RowGraph {
    int nodeColumn = 0;        // 本次提交节点所在列
    int nodeColorIndex = 0;    // 节点颜色索引
    QVector<GraphEdge> edges;  // 本行需要绘制的所有线段
};
Q_DECLARE_METATYPE(RowGraph)

// 一个引用标签（分支/标签/HEAD），用于绘制彩色胶囊。
struct RefBadge {
    QString text;
    int kind;   // 0=HEAD, 1=本地分支, 2=远程分支, 3=标签
};

// 每个树条目存储的自定义数据角色。
namespace CommitRole {
enum {
    Graph = Qt::UserRole + 1,   // RowGraph
    Hash,                       // 完整 hash (QString)
    ShortHash,                  // 短 hash (QString)
    Subject,                    // 提交标题 (QString)
    Author,                     // 作者 (QString)
    RelDate,                    // 相对日期 (QString)
    Refs                        // 引用装饰 (QStringList)
};
}

// VSCode 风格的提交图谱委托：绘制彩色泳道、节点、引用胶囊与提交信息。
class CommitGraphDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit CommitGraphDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    // 设置全局最大列数，用于对齐所有行的文本起始位置。
    void setMaxColumns(int maxColumns) { m_maxColumns = qMax(1, maxColumns); }

    // 根据提交列表计算每行的图谱布局，返回结果并输出所需最大列数。
    static QVector<RowGraph> buildGraph(const QVector<GitService::CommitInfo> &commits,
                                        int *maxColumns);

    // 泳道调色板中第 index 种颜色。
    static QColor laneColor(int index);

    /// 将 git 的 %D 引用字符串列表解析为结构化引用标签。
    static QVector<RefBadge> parseRefs(const QStringList &refs);

    /// 引用标签配色：kind → {背景色, 前景色}。
    /// 0=HEAD, 1=本地分支, 2=远程分支, 3=标签。
    static void badgeColors(int kind, QColor *bg, QColor *fg);

private:
    void paintTextArea(QPainter *painter, const QStyleOptionViewItem &option,
                       const QModelIndex &index, int left, int right) const;

    int m_maxColumns = 1;
};

#endif // COMMIT_GRAPH_DELEGATE_H
