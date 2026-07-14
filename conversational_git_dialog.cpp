#include "conversational_git_dialog.h"
#include "ai_helper.h"
#include "gitservice.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>

// ═══════════════════════════════════════════════════════════════
//  构造
// ═══════════════════════════════════════════════════════════════

ConversationalGitDialog::ConversationalGitDialog(const QString &repoPath,
                                                   QWidget *parent)
    : QDialog(parent)
    , m_repoPath(repoPath)
    , m_thinkingLabel(nullptr)
{
    setWindowTitle(QStringLiteral("AI 智能 Git 助手"));
    resize(600, 650);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ── 聊天区域 ──
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setStyleSheet(QStringLiteral(
        "QScrollArea { background: #f0f2f5; border: none; }"));

    m_chatContainer = new QWidget(m_scrollArea);
    m_chatLayout = new QVBoxLayout(m_chatContainer);
    m_chatLayout->setSpacing(10);
    m_chatLayout->setContentsMargins(14, 14, 14, 14);
    m_chatLayout->addStretch();
    m_scrollArea->setWidget(m_chatContainer);

    rootLayout->addWidget(m_scrollArea, 1);

    // ── 输入区域 ──
    auto *inputFrame = new QFrame(this);
    inputFrame->setFrameShape(QFrame::NoFrame);
    inputFrame->setStyleSheet(QStringLiteral(
        "QFrame { background: #ffffff; border-top: 1px solid #e3e8ef; }"));
    auto *inputLayout = new QHBoxLayout(inputFrame);
    inputLayout->setContentsMargins(14, 10, 14, 10);
    inputLayout->setSpacing(10);

    m_inputEdit = new QLineEdit(inputFrame);
    m_inputEdit->setPlaceholderText(QStringLiteral(
        "输入你想做的事，例如：帮我把 main 分支合并进来…"));
    m_inputEdit->setMinimumHeight(36);
    m_inputEdit->setStyleSheet(QStringLiteral(
        "QLineEdit { border: 1px solid #e3e8ef; border-radius: 10px; "
        "padding: 6px 14px; font-size: 14px; background: #f7f8fa; }"
        "QLineEdit:focus { border-color: #2f6fed; background: #ffffff; }"));

    m_sendBtn = new QPushButton(QStringLiteral("发送"), inputFrame);
    m_sendBtn->setMinimumHeight(36);
    m_sendBtn->setMinimumWidth(72);
    m_sendBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #2f6fed; color: #ffffff; font-weight: 600; "
        "border: none; border-radius: 10px; padding: 6px 16px; font-size: 14px; }"
        "QPushButton:hover { background: #1d5fe0; }"
        "QPushButton:pressed { background: #1a54c8; }"));

    inputLayout->addWidget(m_inputEdit, 1);
    inputLayout->addWidget(m_sendBtn);
    rootLayout->addWidget(inputFrame);

    // ── 连接 ──
    connect(m_sendBtn, &QPushButton::clicked,
            this, &ConversationalGitDialog::onSendClicked);
    connect(m_inputEdit, &QLineEdit::returnPressed,
            this, &ConversationalGitDialog::onInputReturnPressed);

    // ── 欢迎消息 ──
    appendMessage(QStringLiteral("AI 助手"),
                  QStringLiteral("你好！你可以直接用自然语言告诉我你想做什么 Git 操作。\n\n"
                                 "例如：\n"
                                 "• 「帮我把 main 分支合并到当前分支」\n"
                                 "• 「看看最近谁改了 gitservice.cpp」\n"
                                 "• 「把上周关于登录模块的 commit 挑过来」\n"
                                 "• 「撤销我上一次 commit，但保留改动」"),
                  QStringLiteral("#e5edfd"));
}

// ═══════════════════════════════════════════════════════════════
//  消息气泡
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::appendMessage(const QString &sender,
                                              const QString &text,
                                              const QString &bgColor)
{
    // 移除末尾 stretch
    if (m_chatLayout->count() > 0) {
        QLayoutItem *last = m_chatLayout->itemAt(m_chatLayout->count() - 1);
        if (last->spacerItem() != nullptr) {
            m_chatLayout->removeItem(last);
            delete last;
        }
    }

    auto *bubble = new QFrame(m_chatContainer);
    bubble->setFrameShape(QFrame::NoFrame);
    bubble->setStyleSheet(QStringLiteral(
        "QFrame { background: %1; border-radius: 12px; }").arg(bgColor));

    auto *bubbleLayout = new QVBoxLayout(bubble);
    bubbleLayout->setContentsMargins(14, 10, 14, 10);
    bubbleLayout->setSpacing(4);

    // 发送者标签
    auto *senderLabel = new QLabel(sender, bubble);
    senderLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-weight: 700; font-size: 12px; color: #6b7280; "
        "background: transparent; border: none; }"));
    bubbleLayout->addWidget(senderLabel);

    // 内容
    auto *textLabel = new QLabel(text, bubble);
    textLabel->setWordWrap(true);
    textLabel->setTextFormat(Qt::PlainText);
    textLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 14px; color: #1f2a37; "
        "background: transparent; border: none; }"));
    bubbleLayout->addWidget(textLabel);

    m_chatLayout->addWidget(bubble);
    m_chatLayout->addStretch();

    // 滚动到底部
    QTimer::singleShot(50, this, [this]() {
        m_scrollArea->verticalScrollBar()->setValue(
            m_scrollArea->verticalScrollBar()->maximum());
    });
}

// ═══════════════════════════════════════════════════════════════
//  发送
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::onInputReturnPressed()
{
    onSendClicked();
}

void ConversationalGitDialog::onSendClicked()
{
    const QString text = m_inputEdit->text().trimmed();
    if (text.isEmpty()) return;

    m_inputEdit->clear();
    m_inputEdit->setEnabled(false);
    m_sendBtn->setEnabled(false);

    // 显示用户消息
    appendMessage(QStringLiteral("你"), text, QStringLiteral("#d5f5c2"));

    // 思考中
    showThinking();

    // 异步调用 AI
    const QString prompt = ConversationalGit::buildAIPrompt(m_repoPath, text);

    const QString apiUrl = getAIApiUrl();
    const QString apiKey = getAIApiKey();
    const QString model  = getAIModel();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        removeThinking();
        appendMessage(QStringLiteral("AI 助手"),
                      QStringLiteral("请先在「设置 → AI 设置」中配置 API 地址和密钥。"),
                      QStringLiteral("#ffeef0"));
        m_inputEdit->setEnabled(true);
        m_sendBtn->setEnabled(true);
        m_inputEdit->setFocus();
        return;
    }

    // 在定时器中执行，避免阻塞 UI
    QTimer::singleShot(100, this, [this, prompt, apiUrl, apiKey, model]() {
        const QString result = askAI(apiUrl, apiKey, model, prompt, 60000);

        removeThinking();

        if (result.isEmpty()) {
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("抱歉，AI 调用失败。请检查网络连接和 API 配置。"),
                          QStringLiteral("#ffeef0"));
        } else {
            processAIResponse(result);
        }

        m_inputEdit->setEnabled(true);
        m_sendBtn->setEnabled(true);
        m_inputEdit->setFocus();
    });
}

// ═══════════════════════════════════════════════════════════════
//  思考中动画
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::showThinking()
{
    if (m_thinkingLabel != nullptr) return;

    // 移除末尾 stretch
    if (m_chatLayout->count() > 0) {
        QLayoutItem *last = m_chatLayout->itemAt(m_chatLayout->count() - 1);
        if (last->spacerItem() != nullptr) {
            m_chatLayout->removeItem(last);
            delete last;
        }
    }

    m_thinkingLabel = new QLabel(QStringLiteral("AI 正在思考…"), m_chatContainer);
    m_thinkingLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: #9aa4b2; font-size: 13px; padding: 8px; "
        "background: transparent; border: none; }"));
    m_chatLayout->addWidget(m_thinkingLabel);
    m_chatLayout->addStretch();

    QTimer::singleShot(50, this, [this]() {
        m_scrollArea->verticalScrollBar()->setValue(
            m_scrollArea->verticalScrollBar()->maximum());
    });
}

void ConversationalGitDialog::removeThinking()
{
    if (m_thinkingLabel != nullptr) {
        m_chatLayout->removeWidget(m_thinkingLabel);
        m_thinkingLabel->deleteLater();
        m_thinkingLabel = nullptr;
    }
}

// ═══════════════════════════════════════════════════════════════
//  处理 AI 返回
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::processAIResponse(const QString &rawResponse)
{
    AIGitPlan plan = ConversationalGit::parseAIResponse(rawResponse);

    if (!plan.understood && !plan.needsClarification) {
        // 解析失败 — 直接展示原始返回
        appendMessage(QStringLiteral("AI 助手"),
                      QStringLiteral("（AI 返回无法解析，以下是原始内容）\n\n%1")
                          .arg(rawResponse.left(800)),
                      QStringLiteral("#fff3cd"));
        return;
    }

    if (plan.needsClarification) {
        // AI 需要追问
        appendMessage(QStringLiteral("AI 助手"),
                      plan.clarificationQuestion.isEmpty()
                          ? QStringLiteral("能再详细描述一下你想做什么吗？")
                          : plan.clarificationQuestion,
                      QStringLiteral("#e5edfd"));
        return;
    }

    if (plan.steps.isEmpty()) {
        // 纯咨询，无需执行
        appendMessage(QStringLiteral("AI 助手"),
                      plan.explanation.isEmpty()
                          ? QStringLiteral("已理解你的问题，但不需要执行任何 Git 命令。")
                          : plan.explanation,
                      QStringLiteral("#e5edfd"));
        return;
    }

    // 有执行计划 — 展示并请求确认
    appendPlanCard(plan);
}

// ═══════════════════════════════════════════════════════════════
//  执行计划卡片（带确认按钮）
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::appendPlanCard(const AIGitPlan &plan)
{
    // 移除末尾 stretch
    if (m_chatLayout->count() > 0) {
        QLayoutItem *last = m_chatLayout->itemAt(m_chatLayout->count() - 1);
        if (last->spacerItem() != nullptr) {
            m_chatLayout->removeItem(last);
            delete last;
        }
    }

    auto *card = new QFrame(m_chatContainer);
    card->setFrameShape(QFrame::NoFrame);
    card->setStyleSheet(QStringLiteral(
        "QFrame#planCard { background: #ffffff; border: 1px solid #e3e8ef; "
        "border-radius: 12px; }"));
    card->setObjectName(QStringLiteral("planCard"));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(10);

    // 标题
    auto *titleLabel = new QLabel(QStringLiteral("AI 助手"), card);
    titleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-weight: 700; font-size: 12px; color: #6b7280; "
        "background: transparent; border: none; }"));
    cardLayout->addWidget(titleLabel);

    // 解释
    auto *explLabel = new QLabel(plan.explanation, card);
    explLabel->setWordWrap(true);
    explLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 14px; color: #1f2a37; background: transparent; "
        "border: none; padding: 4px 0; }"));
    cardLayout->addWidget(explLabel);

    // 步骤列表
    for (int i = 0; i < plan.steps.size(); ++i) {
        const GitStep &step = plan.steps[i];

        auto *stepFrame = new QFrame(card);
        stepFrame->setStyleSheet(QStringLiteral(
            "QFrame { background: #f7f8fa; border-radius: 8px; border: none; }"));
        auto *stepLayout = new QHBoxLayout(stepFrame);
        stepLayout->setContentsMargins(12, 8, 12, 8);
        stepLayout->setSpacing(10);

        // 序号 + 描述
        QString labelText = QStringLiteral("▸ %1").arg(step.description);
        auto *stepLabel = new QLabel(labelText, stepFrame);
        stepLabel->setWordWrap(true);
        stepLabel->setStyleSheet(QStringLiteral(
            "QLabel { font-size: 13px; color: #374151; background: transparent; "
            "border: none; }"));
        stepLayout->addWidget(stepLabel, 1);

        // 危险标记
        if (step.destructive) {
            auto *warnLabel = new QLabel(QStringLiteral("⚠ 危险"), stepFrame);
            warnLabel->setStyleSheet(QStringLiteral(
                "QLabel { color: #b31d28; font-weight: 700; font-size: 11px; "
                "background: #ffeef0; border-radius: 4px; padding: 2px 6px; }"));
            stepLayout->addWidget(warnLabel);
        }

        cardLayout->addWidget(stepFrame);
    }

    // 确认 / 取消按钮
    auto *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();

    auto *cancelBtn = new QPushButton(QStringLiteral("取消"), card);
    cancelBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #ffffff; color: #374151; font-weight: 500; "
        "border: 1px solid #d6dce5; border-radius: 8px; padding: 6px 16px; "
        "font-size: 13px; }"
        "QPushButton:hover { background: #f3f5f9; }"));
    btnLayout->addWidget(cancelBtn);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() {
        appendMessage(QStringLiteral("AI 助手"),
                      QStringLiteral("已取消执行。"),
                      QStringLiteral("#f3f5f9"));
    });

    auto *confirmBtn = new QPushButton(QStringLiteral("确认执行"), card);
    confirmBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #2f6fed; color: #ffffff; font-weight: 600; "
        "border: none; border-radius: 8px; padding: 6px 20px; font-size: 13px; }"
        "QPushButton:hover { background: #1d5fe0; }"));
    btnLayout->addWidget(confirmBtn);

    // 捕获 plan 副本用于执行
    AIGitPlan planCopy = plan;
    connect(confirmBtn, &QPushButton::clicked, this, [this, planCopy, card]() {
        // 禁用卡片内的按钮
        for (QPushButton *btn : card->findChildren<QPushButton *>()) {
            btn->setEnabled(false);
        }
        executePlan(planCopy);
    });

    cardLayout->addLayout(btnLayout);
    m_chatLayout->addWidget(card);
    m_chatLayout->addStretch();

    QTimer::singleShot(50, this, [this]() {
        m_scrollArea->verticalScrollBar()->setValue(
            m_scrollArea->verticalScrollBar()->maximum());
    });
}

// ═══════════════════════════════════════════════════════════════
//  执行计划
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::executePlan(const AIGitPlan &plan)
{
    // 检查是否有危险操作
    bool hasDestructive = false;
    QStringList destructiveDescs;
    for (const GitStep &step : plan.steps) {
        if (step.destructive) {
            hasDestructive = true;
            destructiveDescs.append(QStringLiteral("  • %1").arg(step.description));
        }
    }

    if (hasDestructive) {
        int reply = QMessageBox::warning(
            this,
            QStringLiteral("⚠ 危险操作确认"),
            QStringLiteral("以下操作不可逆，确定要继续吗？\n\n%1\n\n"
                           "建议在执行前确保工作区已提交或 stash。")
                .arg(destructiveDescs.join(QStringLiteral("\n"))),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("已取消危险操作。"),
                          QStringLiteral("#f3f5f9"));
            return;
        }
    }

    // 逐步执行
    int completed = 0;
    int failed = 0;
    QStringList results;

    for (int i = 0; i < plan.steps.size(); ++i) {
        const GitStep &step = plan.steps[i];

        // 进度提示
        appendMessage(QStringLiteral("系统"),
                      QStringLiteral("正在执行：%1").arg(step.description),
                      QStringLiteral("#f3f5f9"));

        QApplication::processEvents();

        GitService::Result r = GitService::runGitCommand(
            m_repoPath, step.args, 120000);

        if (r.success) {
            ++completed;
            QString out = r.standardOutput.trimmed();
            if (!out.isEmpty()) {
                results.append(QStringLiteral("✓ %1\n%2").arg(step.description, out));
            } else {
                results.append(QStringLiteral("✓ %1 — 完成").arg(step.description));
            }
        } else {
            ++failed;
            QString err = r.standardError.trimmed();
            if (err.isEmpty()) err = r.standardOutput.trimmed();
            results.append(QStringLiteral("✗ %1 失败：%2").arg(step.description, err));
            // 失败后中止后续步骤
            break;
        }
    }

    // 汇总结果
    QString summary;
    if (failed == 0) {
        summary = QStringLiteral("✅ 全部 %1 步执行成功。\n\n%2")
                      .arg(completed)
                      .arg(results.join(QStringLiteral("\n\n")));
    } else {
        summary = QStringLiteral("⚠ 完成 %1/%2 步（%3 步失败）。\n\n%4")
                      .arg(completed)
                      .arg(plan.steps.size())
                      .arg(failed)
                      .arg(results.join(QStringLiteral("\n\n")));
    }

    appendMessage(QStringLiteral("AI 助手"), summary,
                  failed == 0 ? QStringLiteral("#e5edfd") : QStringLiteral("#fff3cd"));
}
