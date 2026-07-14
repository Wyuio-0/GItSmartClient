#include "conflict_resolve_dialog.h"
#include "ai_helper.h"
#include "gitservice.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

ConflictResolveDialog::ConflictResolveDialog(const QString &repoPath,
                                               const QString &mergeTarget,
                                               QWidget *parent)
    : QDialog(parent)
    , m_repoPath(repoPath)
    , m_mergeTarget(mergeTarget)
    , m_intentEdit(nullptr)
    , m_resultsContainer(nullptr)
    , m_resultsLayout(nullptr)
    , m_applyButton(nullptr)
{
    setWindowTitle(QStringLiteral("AI 冲突智能调解"));
    resize(680, 560);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    // 检测冲突
    QString error;
    m_conflictFiles = ConflictResolver::detectConflicts(m_repoPath, &error);

    if (m_conflictFiles.isEmpty()) {
        auto *layout = new QVBoxLayout(this);
        auto *label = new QLabel(QStringLiteral("当前没有检测到冲突文件。\n\n"
                                                "请先执行合并操作（Merge）产生冲突后再使用此功能。"),
                                 this);
        label->setWordWrap(true);
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
        auto *closeBtn = new QPushButton(QStringLiteral("关闭"), this);
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
        layout->addWidget(closeBtn, 0, Qt::AlignCenter);
        return;
    }

    // 主布局：QStackedWidget 两阶段切换
    auto *mainLayout = new QVBoxLayout(this);
    auto *stack = new QStackedWidget(this);
    mainLayout->addWidget(stack);

    // ── Phase 1: 意图输入 ──
    auto *page1 = new QWidget(this);
    auto *page1Layout = new QVBoxLayout(page1);

    // 冲突文件列表
    QString fileListText;
    int totalConflicts = 0;
    for (const ConflictFile &cf : m_conflictFiles) {
        fileListText += QStringLiteral("• %1（%2 处冲突）\n")
                            .arg(cf.filePath).arg(cf.blocks.size());
        totalConflicts += cf.blocks.size();
    }
    auto *fileListLabel = new QLabel(
        QStringLiteral("检测到 %1 个冲突文件，共 %2 处冲突：\n\n%3")
            .arg(m_conflictFiles.size()).arg(totalConflicts).arg(fileListText),
        page1);
    fileListLabel->setWordWrap(true);
    page1Layout->addWidget(fileListLabel);

    // 意图输入
    page1Layout->addWidget(new QLabel(QStringLiteral("请描述你的合并意图（帮助 AI 做出正确决策）："), page1));
    m_intentEdit = new QTextEdit(page1);
    m_intentEdit->setPlaceholderText(QStringLiteral(
        "例如：\n"
        "• 优先保留 %1 分支的新功能，但用当前分支的代码风格\n"
        "• 两边的接口都要保留，避免删除任何 public 方法\n"
        "• 重点关注性能相关代码，逻辑层面偏向 %1").arg(m_mergeTarget));
    m_intentEdit->setMinimumHeight(100);
    page1Layout->addWidget(m_intentEdit);

    // 快捷模板
    auto *templateLayout = new QHBoxLayout();
    templateLayout->addWidget(new QLabel(QStringLiteral("快捷模板："), page1));
    auto *btnPreferOurs = new QPushButton(QStringLiteral("优先当前分支"), page1);
    auto *btnPreferTheirs = new QPushButton(QStringLiteral("优先 %1").arg(m_mergeTarget), page1);
    auto *btnSmartMerge = new QPushButton(QStringLiteral("智能合并"), page1);
    templateLayout->addWidget(btnPreferOurs);
    templateLayout->addWidget(btnPreferTheirs);
    templateLayout->addWidget(btnSmartMerge);
    templateLayout->addStretch();
    page1Layout->addLayout(templateLayout);

    connect(btnPreferOurs, &QPushButton::clicked, this, [this]() {
        m_intentEdit->setText(QStringLiteral("优先保留当前分支的代码，"
                                             "新分支的功能仅在明确优于当前实现时才采用。"));
    });
    connect(btnPreferTheirs, &QPushButton::clicked, this, [this]() {
        m_intentEdit->setText(QStringLiteral("优先采用 %1 分支的新功能和改动，"
                                             "只保留当前分支中明确需要兼容的逻辑。").arg(m_mergeTarget));
    });
    connect(btnSmartMerge, &QPushButton::clicked, this, [this]() {
        m_intentEdit->setText(QStringLiteral("智能合并：保留两边的所有功能，"
                                             "冲突处分析语义后选择最佳方案，"
                                             "避免丢失任何一方的逻辑。"));
    });

    // 按钮
    auto *btnLayout1 = new QHBoxLayout();
    btnLayout1->addStretch();
    auto *cancelBtn = new QPushButton(QStringLiteral("取消"), page1);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    btnLayout1->addWidget(cancelBtn);
    auto *analyzeBtn = new QPushButton(QStringLiteral("开始 AI 分析"), page1);
    analyzeBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1a3300; color: #fcfaf5; font-weight: bold; "
        "border-radius: 6px; padding: 8px 20px; }"));
    connect(analyzeBtn, &QPushButton::clicked, this, &ConflictResolveDialog::onAnalyzeClicked);
    btnLayout1->addWidget(analyzeBtn);
    page1Layout->addLayout(btnLayout1);

    stack->addWidget(page1);  // index 0

    // ── Phase 2: 结果审查（先放占位，AI 返回后填充） ──
    auto *page2 = new QWidget(this);
    auto *page2Layout = new QVBoxLayout(page2);

    auto *resultTitle = new QLabel(QStringLiteral("AI 分析结果"), page2);
    QFont titleFont = resultTitle->font();
    titleFont.setPointSize(14);
    titleFont.setBold(true);
    resultTitle->setFont(titleFont);
    page2Layout->addWidget(resultTitle);

    // 可滚动的结果区域
    auto *scrollArea = new QScrollArea(page2);
    scrollArea->setWidgetResizable(true);
    m_resultsContainer = new QWidget(scrollArea);
    m_resultsLayout = new QVBoxLayout(m_resultsContainer);
    m_resultsLayout->setSpacing(12);
    scrollArea->setWidget(m_resultsContainer);
    page2Layout->addWidget(scrollArea, 1);

    // 底部按钮
    auto *btnLayout2 = new QHBoxLayout();
    auto *acceptAllBtn = new QPushButton(QStringLiteral("全部接受"), page2);
    connect(acceptAllBtn, &QPushButton::clicked, this, &ConflictResolveDialog::onAcceptAllClicked);
    btnLayout2->addWidget(acceptAllBtn);
    btnLayout2->addStretch();
    auto *backBtn = new QPushButton(QStringLiteral("返回修改意图"), page2);
    connect(backBtn, &QPushButton::clicked, this, [stack]() {
        stack->setCurrentIndex(0);
    });
    btnLayout2->addWidget(backBtn);
    m_applyButton = new QPushButton(QStringLiteral("应用已接受的修改"), page2);
    m_applyButton->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1a3300; color: #fcfaf5; font-weight: bold; "
        "border-radius: 6px; padding: 8px 20px; }"));
    connect(m_applyButton, &QPushButton::clicked, this, &ConflictResolveDialog::onApplyClicked);
    m_applyButton->setEnabled(false);
    btnLayout2->addWidget(m_applyButton);
    page2Layout->addLayout(btnLayout2);

    stack->addWidget(page2);  // index 1
}

ConflictResolveDialog::~ConflictResolveDialog() = default;

QVector<ConflictResolution> ConflictResolveDialog::acceptedResolutions() const
{
    QVector<ConflictResolution> accepted;
    for (const ConflictResolution &r : m_resolutions) {
        if (r.accepted) {
            accepted.append(r);
        }
    }
    return accepted;
}

void ConflictResolveDialog::onAnalyzeClicked()
{
    const QString intent = m_intentEdit->toPlainText().trimmed();
    if (intent.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未输入意图"),
                                 QStringLiteral("请先输入合并意图再开始 AI 分析。"));
        return;
    }

    // 切到 Phase 2，显示加载中
    auto *stack = findChild<QStackedWidget *>();
    if (stack != nullptr) {
        stack->setCurrentIndex(1);
    }

    // 清除旧结果
    QLayoutItem *child;
    while ((child = m_resultsLayout->takeAt(0)) != nullptr) {
        if (child->widget() != nullptr) {
            child->widget()->deleteLater();
        }
        delete child;
    }
    m_resolutions.clear();

    auto *loadingLabel = new QLabel(
        QStringLiteral("正在调用 AI 分析 %1 处冲突，请稍候...")
            .arg([this]() {
                int total = 0;
                for (const auto &f : m_conflictFiles) total += f.blocks.size();
                return total;
            }()),
        m_resultsContainer);
    loadingLabel->setAlignment(Qt::AlignCenter);
    auto *progressBar = new QProgressBar(m_resultsContainer);
    progressBar->setRange(0, 0); // indeterminate
    m_resultsLayout->addWidget(loadingLabel);
    m_resultsLayout->addWidget(progressBar);

    // 异步调用 AI（用 QTimer 避免阻塞 UI）
    QTimer::singleShot(100, this, [this, intent]() {
        const QString prompt = ConflictResolver::buildAIRequest(m_conflictFiles, intent);

        const QString apiUrl = getAIApiUrl();
        const QString apiKey = getAIApiKey();
        const QString model = getAIModel();

        if (apiUrl.isEmpty() || apiKey.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("AI 未配置"),
                                 QStringLiteral("请先通过 AI 设置按钮配置 API 地址和密钥。"));
            // 返回 Phase 1
            auto *stack = findChild<QStackedWidget *>();
            if (stack != nullptr) stack->setCurrentIndex(0);
            return;
        }

        const QString result = askAI(apiUrl, apiKey, model, prompt);

        if (result.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("AI 调用失败"),
                                 QStringLiteral("AI 返回为空，请检查网络连接和 API 配置。"));
            auto *stack = findChild<QStackedWidget *>();
            if (stack != nullptr) stack->setCurrentIndex(0);
            return;
        }

        m_resolutions = ConflictResolver::parseAIResponse(result, m_conflictFiles);

        if (m_resolutions.isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("解析失败"),
                                 QStringLiteral("AI 返回了内容但无法解析为冲突解决方案。\n\n"
                                                "AI 返回内容（前 500 字符）：\n%1")
                                     .arg(result.left(500)));
            auto *stack = findChild<QStackedWidget *>();
            if (stack != nullptr) stack->setCurrentIndex(0);
            return;
        }

        // 构建结果 UI
        buildResultsUI();
    });
}

void ConflictResolveDialog::buildResultsUI()
{
    // 清除加载中
    QLayoutItem *child;
    while ((child = m_resultsLayout->takeAt(0)) != nullptr) {
        if (child->widget() != nullptr) child->widget()->deleteLater();
        delete child;
    }

    // 按文件分组（存全局索引）
    QMap<QString, QVector<int>> grouped;  // filePath → list of global indices
    for (int i = 0; i < m_resolutions.size(); ++i) {
        grouped[m_resolutions[i].filePath].append(i);
    }

    for (auto it = grouped.constBegin(); it != grouped.constEnd(); ++it) {
        const QString &filePath = it.key();
        const QVector<int> &indices = it.value();

        // 找到对应的 ConflictFile 获取冲突信息
        const ConflictFile *cf = nullptr;
        for (const ConflictFile &f : m_conflictFiles) {
            if (f.filePath == filePath) { cf = &f; break; }
        }

        auto *fileGroup = new QGroupBox(filePath, m_resultsContainer);
        auto *fileLayout = new QVBoxLayout(fileGroup);

        for (int globalIdx : indices) {
            const ConflictResolution &res = m_resolutions[globalIdx];
            const ConflictBlock *block = nullptr;
            if (cf != nullptr && res.blockIndex < cf->blocks.size()) {
                block = &cf->blocks[res.blockIndex];
            }

            auto *conflictBox = new QGroupBox(
                QStringLiteral("冲突 #%1").arg(res.blockIndex + 1), fileGroup);
            auto *conflictLayout = new QVBoxLayout(conflictBox);

            // 显示冲突
            if (block != nullptr) {
                auto *oursLabel = new QLabel(
                    QStringLiteral("<b>当前分支（%1）：</b>").arg(block->labelOurs), conflictBox);
                oursLabel->setStyleSheet(QStringLiteral("color: #b31d28;"));
                conflictLayout->addWidget(oursLabel);

                auto *oursText = new QTextEdit(conflictBox);
                oursText->setPlainText(block->oursContent);
                oursText->setReadOnly(true);
                oursText->setMaximumHeight(80);
                conflictLayout->addWidget(oursText);

                auto *theirsLabel = new QLabel(
                    QStringLiteral("<b>%1 分支：</b>").arg(block->labelTheirs), conflictBox);
                theirsLabel->setStyleSheet(QStringLiteral("color: #22863a;"));
                conflictLayout->addWidget(theirsLabel);

                auto *theirsText = new QTextEdit(conflictBox);
                theirsText->setPlainText(block->theirsContent);
                theirsText->setReadOnly(true);
                theirsText->setMaximumHeight(80);
                conflictLayout->addWidget(theirsText);
            }

            // AI 建议
            auto *aiLabel = new QLabel(QStringLiteral("<b>AI 建议：</b>"), conflictBox);
            aiLabel->setStyleSheet(QStringLiteral("color: #1a3300;"));
            conflictLayout->addWidget(aiLabel);

            auto *aiText = new QTextEdit(conflictBox);
            aiText->setPlainText(res.resolvedCode);
            aiText->setReadOnly(true);
            aiText->setMaximumHeight(80);
            conflictLayout->addWidget(aiText);

            if (!res.reason.isEmpty()) {
                auto *reasonLabel = new QLabel(
                    QStringLiteral("理由：%1").arg(res.reason), conflictBox);
                reasonLabel->setStyleSheet(QStringLiteral("color: #666; font-style: italic;"));
                reasonLabel->setWordWrap(true);
                conflictLayout->addWidget(reasonLabel);
            }

            // 接受/拒绝按钮
            auto *btnLayout = new QHBoxLayout();
            auto *acceptBtn = new QPushButton(QStringLiteral("接受"), conflictBox);
            auto *rejectBtn = new QPushButton(QStringLiteral("拒绝"), conflictBox);
            acceptBtn->setCheckable(true);
            rejectBtn->setCheckable(true);

            // 跟踪按钮状态
            const int idx = globalIdx;
            acceptBtn->setChecked(res.accepted);
            rejectBtn->setChecked(!res.accepted);

            connect(acceptBtn, &QPushButton::clicked, this, [this, idx, acceptBtn, rejectBtn]() {
                m_resolutions[idx].accepted = true;
                acceptBtn->setChecked(true);
                rejectBtn->setChecked(false);
                acceptBtn->setStyleSheet(
                    QStringLiteral("QPushButton { background: #22863a; color: white; "
                                   "border-radius: 4px; font-weight: bold; }"));
                rejectBtn->setStyleSheet(QString());
                updateApplyButton();
            });
            connect(rejectBtn, &QPushButton::clicked, this, [this, idx, acceptBtn, rejectBtn]() {
                m_resolutions[idx].accepted = false;
                rejectBtn->setChecked(true);
                acceptBtn->setChecked(false);
                rejectBtn->setStyleSheet(
                    QStringLiteral("QPushButton { background: #b31d28; color: white; "
                                   "border-radius: 4px; font-weight: bold; }"));
                acceptBtn->setStyleSheet(QString());
                updateApplyButton();
            });

            // 初始状态
            if (res.accepted) {
                acceptBtn->setStyleSheet(
                    QStringLiteral("QPushButton { background: #22863a; color: white; "
                                   "border-radius: 4px; font-weight: bold; }"));
            } else {
                rejectBtn->setStyleSheet(
                    QStringLiteral("QPushButton { background: #b31d28; color: white; "
                                   "border-radius: 4px; font-weight: bold; }"));
            }

            btnLayout->addWidget(acceptBtn);
            btnLayout->addWidget(rejectBtn);
            btnLayout->addStretch();
            conflictLayout->addLayout(btnLayout);

            fileLayout->addWidget(conflictBox);
        }

        m_resultsLayout->addWidget(fileGroup);
    }

    m_resultsLayout->addStretch();
    updateApplyButton();
}

void ConflictResolveDialog::onAcceptAllClicked()
{
    for (ConflictResolution &r : m_resolutions) {
        r.accepted = true;
    }
    // 重建 UI 以刷新按钮状态
    buildResultsUI();
}

void ConflictResolveDialog::onApplyClicked()
{
    const QVector<ConflictResolution> accepted = acceptedResolutions();
    if (accepted.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("未接受任何修改"),
                                 QStringLiteral("请先至少接受一个 AI 建议。"));
        return;
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        QStringLiteral("确认应用"),
        QStringLiteral("将应用 %1 个已接受的修改到冲突文件。\n"
                       "未接受的冲突将保留原始标记供手动解决。\n\n确定继续？")
            .arg(accepted.size()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    // 逐个文件应用
    int applied = 0;
    for (const ConflictFile &cf : m_conflictFiles) {
        // 收集该文件的所有已接受 resolution
        QVector<ConflictResolution> fileAccepted;
        for (const ConflictResolution &r : accepted) {
            if (r.filePath == cf.filePath) {
                fileAccepted.append(r);
            }
        }
        if (fileAccepted.isEmpty()) continue;

        const QString resolvedContent = ConflictResolver::applyResolutions(cf, fileAccepted);
        const GitService::Result result = GitService::resolveConflictFile(
            m_repoPath, cf.filePath, resolvedContent);
        if (result.success) {
            applied += fileAccepted.size();
        }
    }

    QMessageBox::information(this,
                             QStringLiteral("应用完成"),
                             QStringLiteral("已成功应用 %1 处冲突解决方案。\n"
                                            "请检查文件后执行 commit 完成合并。").arg(applied));
    accept();
}

void ConflictResolveDialog::updateApplyButton()
{
    m_applyButton->setEnabled(!acceptedResolutions().isEmpty());
}
