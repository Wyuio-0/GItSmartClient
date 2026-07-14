#include "semantic_diff_dialog.h"
#include "ai_helper.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QPalette>
#include <QVBoxLayout>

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
    resize(720, 560);
    setMinimumSize(520, 400);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(12);

    // ── 标题 ──
    m_titleLabel = new QLabel(QStringLiteral("🔮 AI 语义分析：%1").arg(filePath), this);
    m_titleLabel->setStyleSheet(QStringLiteral(
        "font-size:16px; font-weight:700; color:#111827; padding:4px 0;"));
    root->addWidget(m_titleLabel);

    // ── 状态 ──
    m_statusLabel = new QLabel(QStringLiteral("⏳ AI 正在分析代码变更意图…"), this);
    m_statusLabel->setStyleSheet(QStringLiteral(
        "color:#6b7280; font-size:13px; padding:4px 0;"));
    root->addWidget(m_statusLabel);

    // ── 结果视图 ──
    m_resultView = new QTextEdit(this);
    m_resultView->setReadOnly(true);
    m_resultView->setStyleSheet(QStringLiteral(
        "QTextEdit { background:#ffffff; border:1px solid #e3e8ef; border-radius:10px; "
        "font-family:'Segoe UI','Microsoft YaHei',sans-serif; font-size:14px; padding:8px; }"));
    m_resultView->setHtml(QStringLiteral(
        "<div style='color:#9aa4b2;padding:60px;text-align:center;'>"
        "AI 正在思考…<br>请稍候</div>"));
    root->addWidget(m_resultView, 1);

    // ── 按钮栏 ──
    auto *btnBar = new QHBoxLayout();
    btnBar->addStretch();

    m_refreshBtn = new QPushButton(QStringLiteral("重新分析"), this);
    m_refreshBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#ffffff; border:1px solid #d6dce5; border-radius:8px; "
        "padding:8px 18px; color:#374151; font-weight:500; }"
        "QPushButton:hover { background:#f3f5f9; }"));
    btnBar->addWidget(m_refreshBtn);

    m_closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    m_closeBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#2f6fed; border:none; border-radius:8px; "
        "padding:8px 22px; color:#ffffff; font-weight:600; }"
        "QPushButton:hover { background:#1d5fe0; }"));
    btnBar->addWidget(m_closeBtn);

    root->addLayout(btnBar);

    // ── 连接 ──
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_refreshBtn, &QPushButton::clicked, this, &SemanticDiffDialog::performAnalysis);

    // 启动分析
    QApplication::processEvents();
    performAnalysis();
}

void SemanticDiffDialog::performAnalysis()
{
    m_refreshBtn->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("⏳ AI 正在分析代码变更意图…"));
    m_resultView->setHtml(QStringLiteral(
        "<div style='color:#9aa4b2;padding:60px;text-align:center;'>"
        "AI 正在思考…<br>请稍候</div>"));
    QApplication::processEvents();

    const QString apiUrl = getAIApiUrl();
    const QString apiKey = getAIApiKey();
    const QString model  = getAIModel();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        m_statusLabel->setText(QStringLiteral("❌ AI 未配置"));
        m_resultView->setHtml(QStringLiteral(
            "<div style='color:#dc2626;padding:40px;text-align:center;'>"
            "请先在 设置 → AI 设置 中填写 API 信息并保存。</div>"));
        m_refreshBtn->setEnabled(true);
        return;
    }

    QString diffToAnalyze = m_diffContent;
    if (diffToAnalyze.trimmed().isEmpty()) {
        // 没有 diff（如未跟踪新文件），直接用文件内容
        diffToAnalyze = getFileDiff(m_repoPath, m_filePath);
        if (diffToAnalyze.trimmed().isEmpty()) {
            m_statusLabel->setText(QStringLiteral("⚠ 无可用内容供分析"));
            m_resultView->setHtml(QStringLiteral(
                "<div style='color:#d97706;padding:40px;text-align:center;'>"
                "无法获取该文件的 diff 或内容，请确认文件存在且可读。</div>"));
            m_refreshBtn->setEnabled(true);
            return;
        }
        // 给新文件内容加个标记
        if (!diffToAnalyze.startsWith(QStringLiteral("diff "))) {
            diffToAnalyze = QStringLiteral("（新文件 / 无 diff，以下是文件内容）\n") + diffToAnalyze;
        }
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
        m_resultView->setHtml(QStringLiteral(
            "<div style='color:#dc2626;padding:40px;text-align:center;'>"
            "AI 调用失败，请检查网络连接和 AI 设置。</div>"));
    } else {
        const SemanticDiffResult result = SemanticDiff::parseResponse(rawResponse);
        if (!result.success) {
            m_statusLabel->setText(QStringLiteral("⚠ AI 响应解析失败（显示原始响应）"));
            m_resultView->setPlainText(rawResponse);
        } else {
            m_statusLabel->setText(QStringLiteral("✅ 语义分析完成"));
            renderResult(result);
        }
    }

    m_refreshBtn->setEnabled(true);
}

void SemanticDiffDialog::renderResult(const SemanticDiffResult &result)
{
    m_resultView->setHtml(buildResultHtml(result));
}

QString SemanticDiffDialog::buildResultHtml(const SemanticDiffResult &result) const
{
    const QPalette pal = palette();
    const bool isDark = pal.color(QPalette::Base).lightness() < 128;

    const QString textColor    = isDark ? QStringLiteral("#e6edf3") : QStringLiteral("#1f2a37");
    const QString cardBg       = isDark ? QStringLiteral("#1c2128") : QStringLiteral("#f7f9fc");
    const QString cardBorder   = isDark ? QStringLiteral("#30363d") : QStringLiteral("#e3e8ef");
    const QString accentColor  = QStringLiteral("#2f6fed");
    const QString warnColor    = isDark ? QStringLiteral("#d29922") : QStringLiteral("#b88a00");
    const QString tagBg        = isDark ? QStringLiteral("#1a2940") : QStringLiteral("#e5edfd");
    const QString tagColor     = isDark ? QStringLiteral("#79c0ff") : QStringLiteral("#1d5fe0");

    auto card = [&](const QString &title, const QString &icon, const QString &body,
                    const QString &bodyColor) {
        return QStringLiteral(
            "<div style='background:%1;border:1px solid %2;border-radius:10px;"
            "padding:16px;margin-bottom:12px;'>"
            "<div style='font-size:13px;font-weight:700;color:%3;margin-bottom:8px;'>"
            "%4 %5</div>"
            "<div style='font-size:14px;color:%6;line-height:1.7;'>%7</div>"
            "</div>")
            .arg(cardBg, cardBorder, accentColor, icon, title, bodyColor, body);
    };

    auto tag = [&](const QString &text, int index) {
        return QStringLiteral(
            "<span style='display:inline-block;background:%1;color:%2;"
            "border-radius:6px;padding:3px 10px;margin:2px 4px 2px 0;"
            "font-size:13px;'>%3. %4</span>")
            .arg(tagBg, tagColor, QString::number(index + 1), text.toHtmlEscaped());
    };

    auto listItems = [&](const QStringList &items, const QString &color) {
        QString html;
        for (int i = 0; i < items.size(); ++i) {
            html += QStringLiteral(
                "<div style='margin:6px 0;color:%1;font-size:14px;'>"
                "<span style='color:%2;font-weight:600;'>%3.</span> %4</div>")
                .arg(color, accentColor, QString::number(i + 1),
                     items[i].toHtmlEscaped());
        }
        return html;
    };

    QString html;
    html += QStringLiteral("<div style='font-family:\"Segoe UI\",\"Microsoft YaHei\",sans-serif;'>");

    // ── 1. 摘要 ──
    html += card(QStringLiteral("变更摘要"), QStringLiteral("📋"),
                 QStringLiteral("<b>%1</b>").arg(result.summary.toHtmlEscaped()),
                 textColor);

    // ── 2. 意图分析 ──
    if (!result.intentAnalysis.isEmpty()) {
        html += card(QStringLiteral("意图分析"), QStringLiteral("💡"),
                     result.intentAnalysis.toHtmlEscaped(), textColor);
    }

    // ── 3. 关键变更点 ──
    if (!result.keyChanges.isEmpty()) {
        QString tagsHtml;
        for (int i = 0; i < result.keyChanges.size(); ++i) {
            tagsHtml += tag(result.keyChanges[i], i);
        }
        html += card(QStringLiteral("关键变更点"), QStringLiteral("🔑"), tagsHtml,
                     textColor);
    }

    // ── 4. 影响评估 ──
    if (!result.impactAssessment.isEmpty()) {
        const bool hasRisk =
            result.impactAssessment.contains(QStringLiteral("风险"))
            || result.impactAssessment.contains(QStringLiteral("危险"))
            || result.impactAssessment.contains(QStringLiteral("空指针"))
            || result.impactAssessment.contains(QStringLiteral("崩溃"))
            || result.impactAssessment.contains(QStringLiteral("泄漏"));
        const QString icon = hasRisk ? QStringLiteral("⚠️") : QStringLiteral("📊");
        const QString color = hasRisk ? warnColor : textColor;
        html += card(QStringLiteral("影响评估"), icon,
                     result.impactAssessment.toHtmlEscaped(), color);
    }

    // ── 5. Code Review 建议 ──
    if (!result.suggestions.isEmpty()) {
        html += card(QStringLiteral("Code Review 建议"), QStringLiteral("🔍"),
                     listItems(result.suggestions, textColor), textColor);
    }

    html += QStringLiteral("</div>");
    return html;
}
