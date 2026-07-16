#include "git_setup_dialog.h"
#include "gitservice.h"

#include <QApplication>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr int DIALOG_W = 480;
constexpr int DIALOG_H = 360;

// 绘制一个简单的 Git 图标（橙色菱形 + 分支线）
QPixmap makeGitIcon(int size)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    // 橙色菱形背景
    QPolygonF diamond;
    const qreal cx = size / 2.0;
    const qreal cy = size / 2.0;
    const qreal r = size * 0.38;
    diamond << QPointF(cx, cy - r)
            << QPointF(cx + r, cy)
            << QPointF(cx, cy + r)
            << QPointF(cx - r, cy);
    p.setBrush(QColor(0xde, 0x4c, 0x2f)); // Git orange
    p.setPen(Qt::NoPen);
    p.drawPolygon(diamond);

    // 白色 Git 简笔
    p.setBrush(Qt::NoBrush);
    QPen whitePen(Qt::white, 2.0);
    whitePen.setCapStyle(Qt::RoundCap);
    whitePen.setJoinStyle(Qt::RoundJoin);
    p.setPen(whitePen);

    const qreal s = size * 0.24;
    // 三条分支线
    p.drawLine(QPointF(cx - s, cy - s * 0.5), QPointF(cx + s, cy - s * 1.2));
    p.drawLine(QPointF(cx - s, cy + s * 0.5), QPointF(cx + s, cy + s * 1.2));
    p.drawLine(QPointF(cx, cy - s * 0.8), QPointF(cx, cy + s * 0.8));
    p.end();
    return pm;
}

} // namespace

GitSetupDialog::GitSetupDialog(Mode mode, QWidget *parent)
    : QDialog(parent)
    , m_mode(mode)
{
    setWindowTitle(mode == Startup
                   ? QStringLiteral("Git 未安装")
                   : QStringLiteral("未检测到 Git"));
    setFixedSize(DIALOG_W, DIALOG_H);
    setWindowFlags((windowFlags() & ~Qt::WindowContextHelpButtonHint) | Qt::Dialog);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 24);
    root->setSpacing(0);

    // ── 顶部：图标 + 标题 ──
    auto *headerLayout = new QHBoxLayout();
    headerLayout->setSpacing(14);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setPixmap(makeGitIcon(48));
    m_iconLabel->setFixedSize(48, 48);
    headerLayout->addWidget(m_iconLabel);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setText(mode == Startup
                          ? QStringLiteral("Git 未安装")
                          : QStringLiteral("未检测到 Git"));
    m_titleLabel->setStyleSheet(QStringLiteral(
        "font-size:18px; font-weight:700; color:#1f2a37;"));
    headerLayout->addWidget(m_titleLabel, 1);
    root->addLayout(headerLayout);
    root->addSpacing(16);

    // ── 说明文字 ──
    m_descLabel = new QLabel(this);
    m_descLabel->setWordWrap(true);
    m_descLabel->setStyleSheet(QStringLiteral(
        "font-size:13px; color:#4b5563; line-height:1.6; padding-right:4px;"));
    if (mode == Startup) {
        m_descLabel->setText(QStringLiteral(
            "Git 智能客户端需要 Git 才能正常使用所有功能。\n\n"
            "Git 是一个开源的分布式版本控制系统，是开发者的基础工具。\n\n"
            "请先安装 Git，然后点击「重新检测」继续。"));
    } else {
        m_descLabel->setText(QStringLiteral(
            "当前操作需要 Git，但系统环境中未检测到 Git 命令。\n\n"
            "请先安装 Git，或点击「跳过」以只读模式浏览。\n"
            "（提交、推送、分支等操作将不可用）"));
    }
    root->addWidget(m_descLabel);
    root->addSpacing(8);

    // ── 功能列表说明 ──
    auto *featureLabel = new QLabel(this);
    featureLabel->setWordWrap(true);
    featureLabel->setStyleSheet(QStringLiteral(
        "font-size:12px; color:#6b7280; padding:10px 12px; "
        "background:#f9fafb; border-radius:6px;"));
    featureLabel->setText(QStringLiteral(
        "安装 Git 后可使用的功能：\n"
        "  ✓ 打开、初始化、克隆仓库\n"
        "  ✓ 提交、推送、拉取、分支管理\n"
        "  ✓ AI 代码审查与语义 Diff\n"
        "  ✓ 合并冲突检测与调解"));
    root->addWidget(featureLabel);
    root->addStretch(1);

    // ── 按钮区 ──
    auto *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(10);

    m_downloadBtn = new QPushButton(QStringLiteral("⬇ 前往 Git 官网下载"), this);
    m_downloadBtn->setCursor(Qt::PointingHandCursor);
    m_downloadBtn->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background:#f0f2f5; color:#1f2a37; border:1px solid #d6dce5;"
        "  padding:8px 16px; border-radius:6px; font-size:13px;"
        "}"
        "QPushButton:hover {"
        "  background:#e5e7eb;"
        "}"));
    btnLayout->addWidget(m_downloadBtn);

    m_retryBtn = new QPushButton(QStringLiteral("🔄 重新检测"), this);
    m_retryBtn->setCursor(Qt::PointingHandCursor);
    m_retryBtn->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background:#2f6fed; color:white; border:none;"
        "  padding:8px 16px; border-radius:6px; font-size:13px; font-weight:600;"
        "}"
        "QPushButton:hover {"
        "  background:#2553c9;"
        "}"));
    btnLayout->addWidget(m_retryBtn);

    m_actionBtn = new QPushButton(
        mode == Startup ? QStringLiteral("退出应用") : QStringLiteral("跳过，继续使用"),
        this);
    m_actionBtn->setCursor(Qt::PointingHandCursor);
    m_actionBtn->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background:transparent; color:#6b7280; border:1px solid #d6dce5;"
        "  padding:8px 16px; border-radius:6px; font-size:13px;"
        "}"
        "QPushButton:hover {"
        "  background:#f3f4f6; color:#1f2a37;"
        "}"));
    btnLayout->addWidget(m_actionBtn);

    root->addLayout(btnLayout);

    // ── 连接信号 ──
    connect(m_downloadBtn, &QPushButton::clicked, this, [this]() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://git-scm.com/downloads")));
    });

    connect(m_retryBtn, &QPushButton::clicked, this, [this]() {
        m_retryBtn->setEnabled(false);
        m_retryBtn->setText(QStringLiteral("检测中…"));
        checkGitAndProceed();
    });

    connect(m_actionBtn, &QPushButton::clicked, this, [this]() {
        if (m_mode == Startup) {
            // 用户选择退出 — reject 让外部调用者判断
            reject();
        } else {
            reject();
        }
    });
}

void GitSetupDialog::checkGitAndProceed()
{
    // 短暂延迟让 UI 更新，然后检测
    QTimer::singleShot(200, this, [this]() {
        const bool available = GitService::isGitAvailable();
        if (available) {
            m_gitReady = true;
            accept();
        } else {
            m_retryBtn->setEnabled(true);
            m_retryBtn->setText(QStringLiteral("🔄 重新检测"));

            // 闪烁红色提示
            m_descLabel->setStyleSheet(QStringLiteral(
                "font-size:13px; color:#dc2626; line-height:1.6; padding-right:4px;"));
            m_descLabel->setText(QStringLiteral(
                "仍未检测到 Git，请确认已正确安装。\n"
                "安装后可能需要重启本应用才能生效。"));
        }
    });
}
