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
    setWindowTitle(QStringLiteral("AI 助手"));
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
    m_inputEdit->setPlaceholderText(QStringLiteral("直接跟我聊天，或者让我帮你操作 Git…"));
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
                  QStringLiteral("你好！我是 AI 编程助手。\n\n"
                                 "💬 可以跟我聊任何编程相关的话题：\n"
                                 "• 问技术问题（\"C++ 的虚函数表是怎么实现的？\"）\n"
                                 "• 讨论代码设计（\"这个模块用什么设计模式好？\"）\n"
                                 "• 代码审查建议\n\n"
                                 "🔧 也可以让我帮你操作 Git：\n"
                                 "• \"帮我把 main 分支合并到当前分支\"\n"
                                 "• \"看看最近谁改了 gitservice.cpp\"\n"
                                 "• \"撤销我上一次 commit，但保留改动\"\n"
                                 "• \"把当前分支推送到 origin\"\n\n"
                                 "直接输入你想说的就行！"),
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

    // 记录历史
    m_chatHistory.append(QStringLiteral("用户: %1").arg(text));

    // 思考中
    showThinking();

    // 异步调用 AI
    const QString prompt = ConversationalGit::buildAIPrompt(
        m_repoPath, text, m_chatHistory);

    const QString apiUrl = getAIApiUrl();
    const QString apiKey = getAIApiKey();
    const QString model  = getAIModel();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        removeThinking();
        appendMessage(QStringLiteral("AI 助手"),
                      QStringLiteral("请先在 设置 → AI 设置 中填写 API 信息并保存。"),
                      QStringLiteral("#ffeef0"));
        m_inputEdit->setEnabled(true);
        m_sendBtn->setEnabled(true);
        m_inputEdit->setFocus();
        return;
    }

    // 在定时器中执行，避免阻塞 UI
    QTimer::singleShot(100, this, [this, prompt, apiUrl, apiKey, model, text]() {
        const QString result = askAI(apiUrl, apiKey, model, prompt, 60000);

        removeThinking();

        if (result.isEmpty()) {
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("抱歉，AI 调用失败。请检查网络连接和 API 配置。"),
                          QStringLiteral("#ffeef0"));
            m_chatHistory.append(QStringLiteral("AI: [调用失败]"));
        } else {
            // 记录 AI 回复（截取前 500 字符用于历史上下文）
            m_chatHistory.append(QStringLiteral("AI: %1").arg(result.left(500)));
            processAIResponse(result);
        }

        // 限制历史长度
        while (m_chatHistory.size() > 20) {
            m_chatHistory.removeFirst();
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

    if (m_chatLayout->count() > 0) {
        QLayoutItem *last = m_chatLayout->itemAt(m_chatLayout->count() - 1);
        if (last->spacerItem() != nullptr) {
            m_chatLayout->removeItem(last);
            delete last;
        }
    }

    m_thinkingLabel = new QLabel(QStringLiteral("AI 正在思考") + QStringLiteral("…"), m_chatContainer);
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

    // ── 先展示 chatMessage（如果有） ──
    if (!plan.chatMessage.isEmpty()) {
        appendMessage(QStringLiteral("AI 助手"), plan.chatMessage,
                      QStringLiteral("#e5edfd"));
    }

    // ── 追问 ──
    if (plan.needsClarification) {
        appendMessage(QStringLiteral("AI 助手"),
                      plan.clarificationQuestion.isEmpty()
                          ? QStringLiteral("能再详细描述一下吗？")
                          : plan.clarificationQuestion,
                      QStringLiteral("#fff3cd"));
        return;
    }

    // ── 有 Git 操作步骤 → 展示执行计划卡片 ──
    if (!plan.steps.isEmpty()) {
        // 如果 explanation 和 message 不同，explanation 已在卡片里展示
        appendPlanCard(plan);
        return;
    }

    // ── 既没有 steps 也没有 chatMessage（不认识的输入） ──
    if (plan.chatMessage.isEmpty() && plan.steps.isEmpty()
        && !plan.needsClarification) {
        appendMessage(QStringLiteral("AI 助手"),
                      rawResponse.left(1000),
                      QStringLiteral("#f3f5f9"));
    }
}

// ═══════════════════════════════════════════════════════════════
//  执行计划卡片（带确认按钮）
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::appendPlanCard(const AIGitPlan &plan)
{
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
    auto *titleLabel = new QLabel(QStringLiteral("AI 助手 — 执行计划"), card);
    titleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-weight: 700; font-size: 12px; color: #6b7280; "
        "background: transparent; border: none; }"));
    cardLayout->addWidget(titleLabel);

    // 解释
    if (!plan.explanation.isEmpty()) {
        auto *explLabel = new QLabel(plan.explanation, card);
        explLabel->setWordWrap(true);
        explLabel->setStyleSheet(QStringLiteral(
            "QLabel { font-size: 14px; color: #1f2a37; background: transparent; "
            "border: none; padding: 4px 0; }"));
        cardLayout->addWidget(explLabel);
    }

    // 步骤列表
    for (int i = 0; i < plan.steps.size(); ++i) {
        const GitStep &step = plan.steps[i];

        auto *stepFrame = new QFrame(card);
        stepFrame->setStyleSheet(QStringLiteral(
            "QFrame { background: #f7f8fa; border-radius: 8px; border: none; }"));
        auto *stepLayout = new QHBoxLayout(stepFrame);
        stepLayout->setContentsMargins(12, 8, 12, 8);
        stepLayout->setSpacing(10);

        QString labelText = QStringLiteral("▸ %1").arg(step.description);
        auto *stepLabel = new QLabel(labelText, stepFrame);
        stepLabel->setWordWrap(true);
        stepLabel->setStyleSheet(QStringLiteral(
            "QLabel { font-size: 13px; color: #374151; background: transparent; "
            "border: none; }"));
        stepLayout->addWidget(stepLabel, 1);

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

    AIGitPlan planCopy = plan;
    connect(confirmBtn, &QPushButton::clicked, this, [this, planCopy, card]() {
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

    int completed = 0;
    int failed = 0;
    GitStep failedStep;
    QString failedError;
    QStringList results;

    for (int i = 0; i < plan.steps.size(); ++i) {
        const GitStep &step = plan.steps[i];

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
            failedStep = step;
            failedError = r.standardError.trimmed();
            if (failedError.isEmpty()) failedError = r.standardOutput.trimmed();
            break;
        }
    }

    QString summary;
    if (failed == 0) {
        summary = QStringLiteral("✅ 全部 %1 步执行成功。")
                      .arg(completed)
                  + QStringLiteral("\n\n") + results.join(QStringLiteral("\n\n"));
        appendMessage(QStringLiteral("AI 助手"), summary,
                      QStringLiteral("#e5edfd"));
    } else {
        // ── 识别 push 被拒（远端有新提交）──
        const bool isPushRejected = failedError.contains(QStringLiteral("rejected"))
                                 || failedError.contains(QStringLiteral("fetch first"))
                                 || failedError.contains(QStringLiteral("non-fast-forward"));

        if (isPushRejected && failedStep.command == QStringLiteral("git")) {
            // 提取远端和分支名
            QString remote = QStringLiteral("origin");
            QString branch;
            for (int j = 0; j < failedStep.args.size(); ++j) {
                if (failedStep.args[j] == QStringLiteral("push") && j + 1 < failedStep.args.size()) {
                    // push 后面的可能是 remote 或 remote branch
                    remote = failedStep.args[j + 1];
                }
                // 找分支名（通常是最后一个参数，如 origin/main）
                if (j == failedStep.args.size() - 1) {
                    const QString lastArg = failedStep.args[j];
                    if (lastArg.contains(QLatin1Char('/'))) {
                        branch = lastArg.section(QLatin1Char('/'), 1);
                    }
                }
            }
            // 获取当前分支
            if (branch.isEmpty()) {
                branch = GitService::getCurrentBranch(m_repoPath);
            }

            summary = QStringLiteral(
                "⚠ Push 被拒绝 — 远端有比你更新的提交。\n\n"
                "原因：远端 %1/%2 包含你本地没有的提交，"
                "直接 push 会覆盖他人的工作。\n\n"
                "💡 解决方法：先拉取远端最新代码，合并后再推送。")
                .arg(remote, branch);

            appendMessage(QStringLiteral("AI 助手"), summary,
                          QStringLiteral("#fff3cd"));

            // ── 恢复卡片：Pull + Push ──
            appendRecoveryCard(remote, branch);
        } else {
            // 普通错误
            summary = QStringLiteral("⚠ 完成 %1/%2 步（%3 步失败）。")
                          .arg(completed)
                          .arg(plan.steps.size())
                          .arg(failed)
                      + QStringLiteral("\n\n")
                      + QStringLiteral("✗ %1\n失败原因：%2")
                          .arg(failedStep.description,
                               failedError.length() > 300
                                   ? failedError.left(300) + QStringLiteral("…")
                                   : failedError);
            appendMessage(QStringLiteral("AI 助手"), summary,
                          QStringLiteral("#fff3cd"));
        }
    }
}

// ═══════════════════════════════════════════════════════════════
//  恢复卡片：push 被拒时提供 Pull + Push 一键恢复
// ═══════════════════════════════════════════════════════════════

void ConversationalGitDialog::appendRecoveryCard(const QString &remote,
                                                   const QString &branch)
{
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
        "QFrame#recoveryCard { background: #ffffff; border: 1px solid #f0c060; "
        "border-radius: 12px; }"));
    card->setObjectName(QStringLiteral("recoveryCard"));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(10);

    // 标题
    auto *titleLabel = new QLabel(
        QStringLiteral("🔄 自动恢复：Pull + Push"), card);
    titleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-weight: 700; font-size: 13px; color: #b88a00; "
        "background: transparent; border: none; }"));
    cardLayout->addWidget(titleLabel);

    // 说明
    auto *descLabel = new QLabel(
        QStringLiteral("将执行以下操作：\n"
                       "1. git pull --rebase %1 %2   （拉取并变基到最新）\n"
                       "2. git push %1 %2            （推送你的提交）\n\n"
                       "如果有冲突，需要你先手动解决再提交。")
            .arg(remote, branch), card);
    descLabel->setWordWrap(true);
    descLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 13px; color: #374151; background: transparent; "
        "border: none; padding: 4px 0; }"));
    cardLayout->addWidget(descLabel);

    // 按钮
    auto *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();

    auto *cancelBtn = new QPushButton(QStringLiteral("不了"), card);
    cancelBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #ffffff; color: #374151; font-weight: 500; "
        "border: 1px solid #d6dce5; border-radius: 8px; padding: 6px 16px; "
        "font-size: 13px; }"
        "QPushButton:hover { background: #f3f5f9; }"));
    btnLayout->addWidget(cancelBtn);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() {
        appendMessage(QStringLiteral("AI 助手"),
                      QStringLiteral("好的，已取消。你可以手动执行 git pull --rebase 后再 push。"),
                      QStringLiteral("#f3f5f9"));
    });

    auto *recoverBtn = new QPushButton(QStringLiteral("执行 Pull + Push"), card);
    recoverBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #2f6fed; color: #ffffff; font-weight: 600; "
        "border: none; border-radius: 8px; padding: 6px 20px; font-size: 13px; }"
        "QPushButton:hover { background: #1d5fe0; }"));
    btnLayout->addWidget(recoverBtn);

    // 恢复操作
    const QString repoPath = m_repoPath;
    connect(recoverBtn, &QPushButton::clicked, this,
            [this, card, remote, branch, repoPath]() {
        for (QPushButton *btn : card->findChildren<QPushButton *>()) {
            btn->setEnabled(false);
        }

        // Step 1: pull --rebase
        appendMessage(QStringLiteral("系统"),
                      QStringLiteral("正在执行：git pull --rebase %1 %2").arg(remote, branch),
                      QStringLiteral("#f3f5f9"));
        QApplication::processEvents();

        GitService::Result pullResult = GitService::runGitCommand(
            repoPath,
            QStringList{QStringLiteral("pull"), QStringLiteral("--rebase"),
                        remote, branch},
            120000);

        if (!pullResult.success) {
            QString pullErr = pullResult.standardError.trimmed();
            if (pullErr.isEmpty()) pullErr = pullResult.standardOutput.trimmed();
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("❌ Pull 失败。可能需要手动解决：\n\n%1\n\n"
                                         "常见原因：\n"
                                         "• 本地有未提交的改动 → 先 commit 或 stash\n"
                                         "• 存在冲突无法自动变基 → 手动解决冲突后 git rebase --continue")
                              .arg(pullErr.length() > 400 ? pullErr.left(400) + QStringLiteral("…") : pullErr),
                          QStringLiteral("#ffeef0"));
            return;
        }

        QString pullOut = pullResult.standardOutput.trimmed();
        appendMessage(QStringLiteral("系统"),
                      QStringLiteral("✓ pull --rebase 完成%1")
                          .arg(pullOut.isEmpty()
                                   ? QString()
                                   : QStringLiteral("\n%1").arg(pullOut)),
                      QStringLiteral("#e5edfd"));

        // Step 2: push
        appendMessage(QStringLiteral("系统"),
                      QStringLiteral("正在执行：git push %1 %2").arg(remote, branch),
                      QStringLiteral("#f3f5f9"));
        QApplication::processEvents();

        GitService::Result pushResult = GitService::runGitCommand(
            repoPath,
            QStringList{QStringLiteral("push"), remote, branch},
            120000);

        if (pushResult.success) {
            QString pushOut = pushResult.standardOutput.trimmed();
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("✅ 推送成功！\n\n%1").arg(pushOut),
                          QStringLiteral("#d5f5c2"));
        } else {
            QString pushErr = pushResult.standardError.trimmed();
            if (pushErr.isEmpty()) pushErr = pushResult.standardOutput.trimmed();
            appendMessage(QStringLiteral("AI 助手"),
                          QStringLiteral("❌ Pull 成功但 Push 仍然失败：\n\n%1")
                              .arg(pushErr),
                          QStringLiteral("#ffeef0"));
        }
    });

    cardLayout->addLayout(btnLayout);
    m_chatLayout->addWidget(card);
    m_chatLayout->addStretch();

    QTimer::singleShot(50, this, [this]() {
        m_scrollArea->verticalScrollBar()->setValue(
            m_scrollArea->verticalScrollBar()->maximum());
    });
}
