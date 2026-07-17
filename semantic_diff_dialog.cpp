#include "semantic_diff_dialog.h"
#include "ai_helper.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QTimer>

SemanticDiffDialog::SemanticDiffDialog(const QString &filePath,
                                         const QString &diffContent,
                                         const QString &repoPath,
                                         QWidget *parent)
    : QDialog(parent)
    , m_filePath(filePath)
    , m_diffContent(diffContent)
    , m_repoPath(repoPath)
{
    setWindowTitle(QStringLiteral("AI 语义 Diff — %1").arg(filePath));
    resize(840, 680);
    setMinimumSize(580, 460);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ── 标题栏 ──
    auto *headerLabel = new QLabel(
        QStringLiteral("🔮 AI 语义分析：%1").arg(filePath), this);
    headerLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 15px; font-weight: 700; color: #111827; "
        "padding: 16px 16px 4px 16px; background: #f0f2f5; }"));
    rootLayout->addWidget(headerLabel);

    // ── 状态 ──
    m_statusLabel = new QLabel(QStringLiteral("⏳ AI 正在分析…"), this);
    m_statusLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: #6b7280; font-size: 13px; padding: 0 16px 8px 16px; "
        "background: #f0f2f5; }"));
    rootLayout->addWidget(m_statusLabel);

    // ── 滚动区域（对话气泡风格） ──
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setStyleSheet(QStringLiteral(
        "QScrollArea { background: #f0f2f5; border: none; }"));

    m_chatContainer = new QWidget(m_scrollArea);
    m_chatLayout = new QVBoxLayout(m_chatContainer);
    m_chatLayout->setSpacing(10);
    m_chatLayout->setContentsMargins(14, 4, 14, 14);
    m_chatLayout->addStretch();
    m_scrollArea->setWidget(m_chatContainer);

    rootLayout->addWidget(m_scrollArea, 1);

    // ── 底部按钮栏 ──
    auto *btnFrame = new QFrame(this);
    btnFrame->setStyleSheet(QStringLiteral(
        "QFrame { background: #ffffff; border-top: 1px solid #e3e8ef; }"));
    auto *btnLayout = new QHBoxLayout(btnFrame);
    btnLayout->setContentsMargins(14, 10, 14, 10);
    btnLayout->setSpacing(10);

    btnLayout->addStretch();

    m_refreshBtn = new QPushButton(QStringLiteral("↻ 重新分析"), btnFrame);
    m_refreshBtn->setMinimumHeight(36);
    m_refreshBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #ffffff; color: #374151; font-weight: 500; "
        "border: 1px solid #d6dce5; border-radius: 10px; "
        "padding: 6px 18px; font-size: 13px; }"
        "QPushButton:hover { background: #f3f5f9; }"
        "QPushButton:disabled { color: #d6dce5; }"));
    btnLayout->addWidget(m_refreshBtn);

    auto *closeBtn = new QPushButton(QStringLiteral("关闭"), btnFrame);
    closeBtn->setMinimumHeight(36);
    closeBtn->setMinimumWidth(72);
    closeBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #2f6fed; color: #ffffff; font-weight: 600; "
        "border: none; border-radius: 10px; padding: 6px 20px; font-size: 13px; }"
        "QPushButton:hover { background: #1d5fe0; }"
        "QPushButton:pressed { background: #1a54c8; }"));
    btnLayout->addWidget(closeBtn);

    rootLayout->addWidget(btnFrame);

    // ── 连接 ──
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_refreshBtn, &QPushButton::clicked, this, &SemanticDiffDialog::performAnalysis);

    // ── 立即分析 ──
    QApplication::processEvents();
    performAnalysis();
}

void SemanticDiffDialog::removeTrailingStretch()
{
    if (m_chatLayout->count() > 0) {
        QLayoutItem *last = m_chatLayout->itemAt(m_chatLayout->count() - 1);
        if (last->spacerItem() != nullptr) {
            m_chatLayout->removeItem(last);
            delete last;
        }
    }
}

void SemanticDiffDialog::appendCard(const QString &title, const QString &icon,
                                     const QString &bodyHtml,
                                     const QString &accentColor,
                                     bool isWarning)
{
    removeTrailingStretch();

    auto *card = new QFrame(m_chatContainer);
    card->setFrameShape(QFrame::NoFrame);
    QString borderColor = isWarning ? QStringLiteral("#f0c060") : QStringLiteral("#e3e8ef");
    card->setStyleSheet(QStringLiteral(
        "QFrame { background: #ffffff; border: 1px solid %1; border-radius: 12px; }")
        .arg(borderColor));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(8);

    // 标题行
    auto *titleLabel = new QLabel(
        QStringLiteral("%1 %2").arg(icon, title), card);
    titleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-weight: 700; font-size: 12px; color: %1; "
        "background: transparent; border: none; }").arg(accentColor));
    cardLayout->addWidget(titleLabel);

    // 内容
    auto *bodyLabel = new QLabel(card);
    bodyLabel->setWordWrap(true);
    bodyLabel->setTextFormat(Qt::RichText);
    bodyLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 14px; color: #1f2a37; line-height: 1.6; "
        "background: transparent; border: none; }"));
    bodyLabel->setText(bodyHtml);
    cardLayout->addWidget(bodyLabel);

    m_chatLayout->addWidget(card);
    m_chatLayout->addStretch();

    // 滚到底
    QTimer::singleShot(50, this, [this]() {
        m_scrollArea->verticalScrollBar()->setValue(
            m_scrollArea->verticalScrollBar()->maximum());
    });
}

void SemanticDiffDialog::performAnalysis()
{
    m_refreshBtn->setEnabled(false);

    // 清空旧结果
    while (m_chatLayout->count() > 0) {
        QLayoutItem *item = m_chatLayout->takeAt(0);
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }
    m_chatLayout->addStretch();

    m_statusLabel->setText(QStringLiteral("⏳ AI 正在分析…"));

    const QString apiUrl = getAIApiUrl();
    const QString apiKey = getAIApiKey();
    const QString model  = getAIModel();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        m_statusLabel->setText(QStringLiteral("❌ AI 未配置"));
        appendCard(QStringLiteral("AI 未配置"),
                    QStringLiteral("⚠️"),
                    QStringLiteral("请先在 <b>设置 → AI 设置</b> 中填写 API 信息并保存。"),
                    QStringLiteral("#dc2626"), true);
        m_refreshBtn->setEnabled(true);
        return;
    }

    QString diffToAnalyze = m_diffContent;
    if (diffToAnalyze.trimmed().isEmpty()) {
        m_statusLabel->setText(QStringLiteral("⚠ 无 Diff 内容"));
        appendCard(QStringLiteral("没有可分析的变更"),
                    QStringLiteral("📭"),
                    QStringLiteral("语义 Diff 分析的是 <b>git diff</b> 输出，"
                                   "对于无变更或无 diff 的文件不适用。<br><br>"
                                   "请对已修改的文件使用此功能。"),
                    QStringLiteral("#d97706"), true);
        m_refreshBtn->setEnabled(true);
        return;
    }

    // 限制长度
    if (diffToAnalyze.size() > 12000) {
        diffToAnalyze = diffToAnalyze.left(12000)
                        + QStringLiteral("\n... (diff 过长，已截断)");
    }

    const QString prompt = SemanticDiff::buildPrompt(m_filePath, diffToAnalyze);
    const QString rawResponse = askAI(apiUrl, apiKey, model, prompt,
                                       getAITimeout() * 1000);

    if (rawResponse.isEmpty()) {
        m_statusLabel->setText(QStringLiteral("❌ AI 调用失败"));
        appendCard(QStringLiteral("AI 调用失败"),
                    QStringLiteral("❌"),
                    QStringLiteral("AI 调用失败，请检查网络连接和 AI 设置。"),
                    QStringLiteral("#dc2626"), true);
    } else {
        const SemanticDiffResult result = SemanticDiff::parseResponse(rawResponse);
        if (!result.success) {
            m_statusLabel->setText(QStringLiteral("⚠ AI 响应解析失败"));
            appendCard(QStringLiteral("原始响应"),
                        QStringLiteral("📄"),
                        rawResponse.toHtmlEscaped().left(2000),
                        QStringLiteral("#9aa4b2"), true);
        } else {
            m_statusLabel->setText(QStringLiteral("✅ 语义分析完成"));
            renderResult(result);
        }
    }

    m_refreshBtn->setEnabled(true);
}

void SemanticDiffDialog::renderResult(const SemanticDiffResult &result)
{
    // 1. 变更摘要
    if (!result.summary.isEmpty()) {
        appendCard(QStringLiteral("变更摘要"),
                    QStringLiteral("📋"),
                    QStringLiteral("<b>%1</b>").arg(result.summary.toHtmlEscaped()),
                    QStringLiteral("#2f6fed"));
    }

    // 2. 意图分析
    if (!result.intentAnalysis.isEmpty()) {
        appendCard(QStringLiteral("意图分析"),
                    QStringLiteral("💡"),
                    result.intentAnalysis.toHtmlEscaped(),
                    QStringLiteral("#16a34a"));
    }

    // 3. 关键变更点
    if (!result.keyChanges.isEmpty()) {
        QStringList items;
        for (int i = 0; i < result.keyChanges.size(); ++i) {
            items << QStringLiteral("<b>%1.</b> %2")
                        .arg(i + 1)
                        .arg(result.keyChanges[i].toHtmlEscaped());
        }
        appendCard(QStringLiteral("关键变更点"),
                    QStringLiteral("🔑"),
                    items.join(QStringLiteral("<br>")),
                    QStringLiteral("#7c3aed"));
    }

    // 4. 影响评估
    if (!result.impactAssessment.isEmpty()) {
        const bool hasRisk =
            result.impactAssessment.contains(QStringLiteral("风险"))
            || result.impactAssessment.contains(QStringLiteral("危险"))
            || result.impactAssessment.contains(QStringLiteral("空指针"))
            || result.impactAssessment.contains(QStringLiteral("崩溃"))
            || result.impactAssessment.contains(QStringLiteral("泄漏"));
        const QString icon = hasRisk ? QStringLiteral("⚠️") : QStringLiteral("📊");
        const QString color = hasRisk ? QStringLiteral("#b31d28") : QStringLiteral("#d97706");
        appendCard(QStringLiteral("影响评估"), icon,
                    result.impactAssessment.toHtmlEscaped(),
                    color, hasRisk);
    }

    // 5. Code Review 建议
    if (!result.suggestions.isEmpty()) {
        QStringList sugItems;
        for (int i = 0; i < result.suggestions.size(); ++i) {
            sugItems << QStringLiteral("<b>%1.</b> %2")
                          .arg(i + 1)
                          .arg(result.suggestions[i].toHtmlEscaped());
        }
        appendCard(QStringLiteral("Code Review 建议"),
                    QStringLiteral("🔍"),
                    sugItems.join(QStringLiteral("<br><br>")),
                    QStringLiteral("#ea580c"));
    }
}
