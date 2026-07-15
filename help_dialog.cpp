#include "help_dialog.h"
#include "ui_help_dialog.h"

#include <QFont>
#include <QHeaderView>
#include <QSplitter>
#include <QTextBrowser>
#include <QTreeWidget>
#include <QTreeWidgetItem>

// ════════════════════════════════════════════════════════════════
//  帮助文档内容 — 每个方法返回一段 HTML（QTextBrowser 子集）
// ════════════════════════════════════════════════════════════════

namespace {

// ── 样式外壳 ──
QString wrapHtml(const QString &title, const QString &bodyHtml)
{
    return QStringLiteral(
        "<html>"
        "<head><style>"
        "body { font-family: 'Segoe UI', system-ui, sans-serif; font-size: 14px; "
        "       color: #1f2a37; line-height: 1.7; padding: 16px 20px; }"
        "h1 { font-size: 22px; font-weight: 700; color: #1f2a37; margin: 0 0 12px 0; "
        "     padding-bottom: 8px; border-bottom: 2px solid #2f6fed; }"
        "h2 { font-size: 17px; font-weight: 600; color: #2f6fed; margin: 18px 0 8px 0; }"
        "h3 { font-size: 15px; font-weight: 600; color: #1f2a37; margin: 14px 0 6px 0; }"
        "p  { margin: 6px 0; }"
        "ul { margin: 6px 0; padding-left: 22px; }"
        "ol { margin: 6px 0; padding-left: 22px; }"
        "li { margin: 3px 0; }"
        "pre { background-color: #f5f7fa; border: 1px solid #d6dce5; border-radius: 6px; "
        "      padding: 10px 14px; font-family: 'Consolas', 'Courier New', monospace; "
        "      font-size: 13px; line-height: 1.5; white-space: pre-wrap; margin: 8px 0; }"
        "code { background-color: #f0f2f5; border-radius: 3px; padding: 1px 5px; "
        "       font-family: 'Consolas', 'Courier New', monospace; font-size: 13px; }"
        "pre code { background: none; padding: 0; }"
        "table { border-collapse: collapse; margin: 10px 0; width: 100%; }"
        "th { background-color: #f0f2f5; font-weight: 600; padding: 8px 12px; "
        "     border: 1px solid #d6dce5; text-align: left; }"
        "td { padding: 6px 12px; border: 1px solid #d6dce5; }"
        "tr:nth-child(even) { background-color: #f8f9fb; }"
        ".tag { display: inline-block; background-color: #e8edf5; border-radius: 4px; "
        "       padding: 1px 8px; font-size: 12px; font-weight: 600; color: #2f6fed; }"
        ".warn { background-color: #fff8e1; border-left: 4px solid #f59e0b; padding: 8px 14px; "
        "        border-radius: 4px; margin: 10px 0; }"
        ".tip { background-color: #e8f5e9; border-left: 4px solid #16a34a; padding: 8px 14px; "
        "       border-radius: 4px; margin: 10px 0; }"
        "</style></head>"
        "<body>"
        "<h1>%1</h1>"
        "%2"
        "</body></html>"
    ).arg(title, bodyHtml);
}

QString s(const QString &html)
{
    return html;
}

} // anonymous namespace

// ════════════════════════════════════════════════════════════════
//  构造函数
// ════════════════════════════════════════════════════════════════

HelpDialog::HelpDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::HelpDialog)
{
    ui->setupUi(this);

    // ── 样式 ──
    setWindowTitle(QStringLiteral("使用文档"));
    ui->textContent->setStyleSheet(
        QStringLiteral("QTextBrowser { background-color: #ffffff; border: 1px solid #d6dce5; "
                       "border-radius: 8px; padding: 4px; }"));
    ui->treeContents->setStyleSheet(
        QStringLiteral("QTreeWidget { background-color: #f8f9fb; border: 1px solid #d6dce5; "
                       "border-radius: 8px; padding: 4px; font-size: 13px; }"
                       "QTreeWidget::item { padding: 6px 8px; border-radius: 4px; }"
                       "QTreeWidget::item:selected { background-color: #2f6fed; color: white; }"
                       "QTreeWidget::item:hover { background-color: #e8edf5; }"));

    // 分割器初始化比例
    ui->splitter->setStretchFactor(0, 0);
    ui->splitter->setStretchFactor(1, 1);
    ui->splitter->setSizes({220, 580});

    buildContentMap();
    buildHelpTree();

    // 默认展开所有顶级项
    for (int i = 0; i < ui->treeContents->topLevelItemCount(); ++i)
        ui->treeContents->topLevelItem(i)->setExpanded(true);

    // 选中第一项
    if (QTreeWidgetItem *first = ui->treeContents->topLevelItem(0)) {
        ui->treeContents->setCurrentItem(first);
        onTreeItemClicked(first, 0);
    }

    connect(ui->treeContents, &QTreeWidget::itemClicked,
            this, &HelpDialog::onTreeItemClicked);
    connect(ui->buttonClose, &QPushButton::clicked, this, &QDialog::accept);
}

HelpDialog::~HelpDialog()
{
    delete ui;
}

// ════════════════════════════════════════════════════════════════
//  点击目录项
// ════════════════════════════════════════════════════════════════

void HelpDialog::onTreeItemClicked(QTreeWidgetItem *item, int /*column*/)
{
    if (!item)
        return;
    const QString key = item->data(0, Qt::UserRole).toString();
    if (key.isEmpty())
        return;
    const QString html = m_contentMap.value(key);
    if (!html.isEmpty())
        ui->textContent->setHtml(html);
}

// ════════════════════════════════════════════════════════════════
//  添加目录节点
// ════════════════════════════════════════════════════════════════

QTreeWidgetItem *HelpDialog::addSection(QTreeWidgetItem *parent,
                                         const QString &title,
                                         const QString &key,
                                         const QString &icon)
{
    auto *item = new QTreeWidgetItem();
    item->setText(0, icon.isEmpty() ? title : QStringLiteral("%1 %2").arg(icon, title));
    item->setData(0, Qt::UserRole, key);
    if (parent)
        parent->addChild(item);
    else
        ui->treeContents->addTopLevelItem(item);
    return item;
}

// ════════════════════════════════════════════════════════════════
//  构建目录树
// ════════════════════════════════════════════════════════════════

void HelpDialog::buildHelpTree()
{
    ui->treeContents->clear();

    // 使用 QString::fromUtf8 确保 emoji 图标在任何编译器编码下都正确
    auto icon = [](const char *utf8) { return QString::fromUtf8(utf8); };

    auto *secQuickstart = addSection(nullptr,
        QStringLiteral("快速开始"), QStringLiteral("quickstart"), icon("\xF0\x9F\x93\x96"));
    auto *secInterface  = addSection(nullptr,
        QStringLiteral("界面概览"),  QStringLiteral("interface"),  icon("\xF0\x9F\x96\xA5"));
    addSection(secInterface, QStringLiteral("顶部标题栏"),    QStringLiteral("interface_header"),  icon("\xE2\x94\x9C"));
    addSection(secInterface, QStringLiteral("工具条按钮一览"),QStringLiteral("interface_toolbar"), icon("\xE2\x94\x9C"));
    auto *secRepo = addSection(nullptr,
        QStringLiteral("仓库管理"),  QStringLiteral("repo"),     icon("\xF0\x9F\x93\x81"));
    addSection(secRepo, QStringLiteral("打开本地仓库"), QStringLiteral("repo_open"),  icon("\xE2\x94\x9C"));
    addSection(secRepo, QStringLiteral("初始化新仓库"), QStringLiteral("repo_init"),  icon("\xE2\x94\x9C"));
    addSection(secRepo, QStringLiteral("克隆远程仓库"), QStringLiteral("repo_clone"), icon("\xE2\x94\x94"));
    auto *secFiles = addSection(nullptr,
        QStringLiteral("文件管理"),  QStringLiteral("files"),    icon("\xF0\x9F\x93\x9D"));
    addSection(secFiles, QStringLiteral("文件状态说明"),   QStringLiteral("files_status"), icon("\xE2\x94\x9C"));
    addSection(secFiles, QStringLiteral("文件过滤与搜索"), QStringLiteral("files_filter"), icon("\xE2\x94\x94"));
    auto *secCommit = addSection(nullptr,
        QStringLiteral("提交更改"),  QStringLiteral("commit"),   icon("\xF0\x9F\x92\xBE"));
    auto *secBranch = addSection(nullptr,
        QStringLiteral("分支操作"),  QStringLiteral("branch"),   icon("\xF0\x9F\x8C\xBF"));
    auto *secMerge  = addSection(nullptr,
        QStringLiteral("合并与冲突"),QStringLiteral("merge"),    icon("\xF0\x9F\x94\x80"));
    addSection(secMerge, QStringLiteral("合并分支"),    QStringLiteral("merge_branch"),   icon("\xE2\x94\x9C"));
    addSection(secMerge, QStringLiteral("AI 冲突调解"), QStringLiteral("merge_conflict"), icon("\xE2\x94\x94"));
    auto *secRemote = addSection(nullptr,
        QStringLiteral("远程仓库"),  QStringLiteral("remote"),   icon("\xF0\x9F\x8C\x90"));
    addSection(secRemote, QStringLiteral("推送 Push"),  QStringLiteral("remote_push"),  icon("\xE2\x94\x9C"));
    addSection(secRemote, QStringLiteral("拉取 Pull"),  QStringLiteral("remote_pull"),  icon("\xE2\x94\x9C"));
    addSection(secRemote, QStringLiteral("抓取 Fetch"), QStringLiteral("remote_fetch"), icon("\xE2\x94\x94"));
    auto *secAi = addSection(nullptr,
        QStringLiteral("AI 智能功能"),QStringLiteral("ai"),      icon("\xF0\x9F\xA4\x96"));
    addSection(secAi, QStringLiteral("配置 AI"),        QStringLiteral("ai_setup"),    icon("\xE2\x94\x9C"));
    addSection(secAi, QStringLiteral("AI 对话"),        QStringLiteral("ai_chat"),     icon("\xE2\x94\x9C"));
    addSection(secAi, QStringLiteral("AI 代码审查"),    QStringLiteral("ai_review"),   icon("\xE2\x94\x9C"));
    addSection(secAi, QStringLiteral("AI 语义 Diff"),   QStringLiteral("ai_semantic"), icon("\xE2\x94\x94"));
    auto *secHistory = addSection(nullptr,
        QStringLiteral("提交历史与图谱"), QStringLiteral("history"), icon("\xF0\x9F\x93\x9C"));
    auto *secMisc = addSection(nullptr,
        QStringLiteral("其他功能"), QStringLiteral("misc"), icon("\xF0\x9F\x94\xA7"));
    addSection(secMisc, QStringLiteral("Stash 贮藏"), QStringLiteral("misc_stash"), icon("\xE2\x94\x9C"));
    addSection(secMisc, QStringLiteral("撤销操作"),   QStringLiteral("misc_undo"),  icon("\xE2\x94\x9C"));
    addSection(secMisc, QStringLiteral("标签管理"),   QStringLiteral("misc_tags"),  icon("\xE2\x94\x9C"));
    addSection(secMisc, QStringLiteral("背景设置"),   QStringLiteral("misc_bg"),    icon("\xE2\x94\x94"));
    auto *secFaq = addSection(nullptr,
        QStringLiteral("常见问题"), QStringLiteral("faq"),  icon("\xE2\x9D\x93"));
}

// ════════════════════════════════════════════════════════════════
//  构建内容
// ════════════════════════════════════════════════════════════════

void HelpDialog::buildContentMap()
{
    // ──────────────────────────────────────────────────────────
    //  快速开始
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("quickstart")] = wrapHtml(
        QStringLiteral("快速开始"),
        s(QStringLiteral(
            "<h2>启动应用</h2>"
            "<p>启动 <b>SmartGit 客户端</b> 后，你将看到欢迎页面，包含三个入口：</p>"
            "<table>"
            "<tr><th>按钮</th><th>功能</th></tr>"
            "<tr><td>打开本地仓库</td><td>选择本地已有的 Git 仓库文件夹</td></tr>"
            "<tr><td>初始化本地仓库</td><td>在当前目录创建新的 Git 仓库</td></tr>"
            "<tr><td>克隆远程仓库</td><td>从远程 URL 克隆仓库到本地</td></tr>"
            "</table>"
            "<p>底部还会显示最近打开过的仓库列表，点击即可快速重新打开。</p>"
            "<h2>首次使用流程</h2>"
            "<pre>启动 → 打开 / 克隆仓库 → 进入工作区 → 查看文件状态 → 提交更改 → 推送到远程</pre>"
            "<h2>配置 AI（可选）</h2>"
            "<p>如需使用 AI 功能，点击顶部设置按钮（⚙），进入 <b>AI 设置</b>，填写：</p>"
            "<ul>"
            "<li><b>API 地址</b> — LLM 服务的 URL（如 https://api.openai.com/v1/chat/completions）</li>"
            "<li><b>API Key</b> — 认证密钥</li>"
            "<li><b>模型名称</b> — 如 gpt-4o、deepseek-chat 等</li>"
            "<li><b>超时时间</b> — AI 请求超时秒数（默认 30s）</li>"
            "</ul>"
            "<div class='tip'>设置会持久化保存到本地配置中，下次启动无需重新填写。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  界面概览
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("interface")] = wrapHtml(
        QStringLiteral("界面概览"),
        s(QStringLiteral(
            "<p>进入工作区后，界面从上到下分为以下几个区域：</p>"
            "<h2>布局结构</h2>"
            "<pre>"
            "┌──────────────────────────────────────────────────┐\n"
            "│ [顶部标题栏]  Logo  仓库△  分支△  搜索框...  ⚙ │\n"
            "├──────────────────────────────────────────────────┤\n"
            "│ [工具条]  提交 拉取 推送 抓取 | 分支 合并 贮藏… │\n"
            "├──────────┬──────────────────┬───────────────────┤\n"
            "│          │                  │                   │\n"
            "│ 文件树   │  Diff / 内容预览 │   提交历史 / 图谱  │\n"
            "│          │                  │                   │\n"
            "├──────────┴──────────────────┴───────────────────┤\n"
            "│ [提交栏]  提交信息输入框    [AI生成] [提交]    │\n"
            "├──────────────────────────────────────────────────┤\n"
            "│ [状态栏]  仓库路径 | 文件统计 | 操作状态       │\n"
            "└──────────────────────────────────────────────────┘</pre>"
            "<h2>状态栏</h2>"
            "<p>底部状态栏显示：当前仓库路径、文件变更统计（修改/新增/删除数量）、当前操作状态（如「正在推送…」「合并成功」）。</p>"
        ))
    );

    m_contentMap[QStringLiteral("interface_header")] = wrapHtml(
        QStringLiteral("顶部标题栏"),
        s(QStringLiteral(
            "<h2>仓库按钮</h2>"
            "<p>显示当前仓库路径。点击可弹出菜单：</p>"
            "<ul>"
            "<li>最近打开的仓库列表（点击直接切换）</li>"
            "<li>「打开本地仓库…」</li>"
            "<li>「克隆远程仓库…」</li>"
            "</ul>"
            "<h2>分支按钮</h2>"
            "<p>显示当前所在分支名。点击弹出菜单可快速切换到其他本地分支。</p>"
            "<h2>搜索框</h2>"
            "<p>输入关键字快速搜索文件或提交记录。</p>"
            "<h2>设置按钮（⚙）</h2>"
            "<p>点击弹出设置菜单：AI 设置、背景设置、使用文档。</p>"
        ))
    );

    m_contentMap[QStringLiteral("interface_toolbar")] = wrapHtml(
        QStringLiteral("工具条按钮一览"),
        s(QStringLiteral(
            "<p>工具条将功能按钮按用途分组，每个按钮带有彩色线描图标：</p>"
            "<table>"
            "<tr><th>按钮</th><th>功能</th><th>说明</th></tr>"
            "<tr><td>提交</td><td>Commit</td><td>聚焦提交输入框，填写说明后提交</td></tr>"
            "<tr><td>拉取</td><td>Pull</td><td>从远程拉取最新更改</td></tr>"
            "<tr><td>推送</td><td>Push</td><td>推送本地提交到远程仓库</td></tr>"
            "<tr><td>抓取</td><td>Fetch</td><td>获取远程最新信息但不合并</td></tr>"
            "<tr><td>拉取请求</td><td>PR/MR</td><td>打开远程仓库网页创建 Pull Request</td></tr>"
            "<tr><td>分支</td><td>Branch</td><td>创建、切换、删除分支</td></tr>"
            "<tr><td>合并</td><td>Merge</td><td>合并其他分支到当前分支</td></tr>"
            "<tr><td>贮藏</td><td>Stash</td><td>暂存/恢复工作区修改</td></tr>"
            "<tr><td>撤销</td><td>Undo</td><td>撤销上次提交或重置文件</td></tr>"
            "<tr><td>标签</td><td>Tag</td><td>创建和管理标签</td></tr>"
            "<tr><td>远端</td><td>Remote</td><td>管理远程仓库配置</td></tr>"
            "<tr><td>子模块</td><td>Submodule</td><td>查看子模块信息</td></tr>"
            "<tr><td>AI 审查</td><td>AI Review</td><td>AI 自动审查代码变更</td></tr>"
            "<tr><td>AI 对话</td><td>AI Chat</td><td>用自然语言操作 Git</td></tr>"
            "<tr><td>AI 调解</td><td>AI Conflict</td><td>AI 智能调解合并冲突</td></tr>"
            "<tr><td>AI 语义</td><td>AI Semantic</td><td>语义级 Diff 分析</td></tr>"
            "</table>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  仓库管理
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("repo")] = wrapHtml(
        QStringLiteral("仓库管理"),
        s(QStringLiteral(
            "<p>SmartGit 支持三种方式进入 Git 仓库：</p>"
            "<h2>打开本地仓库</h2>"
            "<ul>"
            "<li>在欢迎页点击「打开本地仓库」</li>"
            "<li>选择包含 <code>.git</code> 目录的文件夹</li>"
            "<li>系统会验证是否为有效 Git 仓库，非仓库目录会触发警告</li>"
            "</ul>"
            "<h2>初始化新仓库</h2>"
            "<ul>"
            "<li>在欢迎页点击「初始化本地仓库」</li>"
            "<li>选择目标目录，执行 <code>git init</code></li>"
            "<li>也支持创建裸仓库（<code>git init --bare</code>）</li>"
            "</ul>"
            "<h2>克隆远程仓库</h2>"
            "<ul>"
            "<li>在欢迎页点击「克隆远程仓库」</li>"
            "<li>输入远程仓库 URL（HTTPS 或 SSH）</li>"
            "<li>选择本地存放目录</li>"
            "<li>克隆过程有进度反馈和错误处理</li>"
            "</ul>"
            "<h2>最近仓库</h2>"
            "<p>欢迎页底部和顶部标题栏的仓库按钮中，都会显示最近打开的仓库列表，点击即可快速重新打开。</p>"
        ))
    );

    m_contentMap[QStringLiteral("repo_open")] = wrapHtml(
        QStringLiteral("打开本地仓库"),
        s(QStringLiteral(
            "<ol>"
            "<li>在欢迎页点击<b>「打开本地仓库」</b>按钮</li>"
            "<li>在弹出的文件选择对话框中，导航到包含 <code>.git</code> 目录的文件夹</li>"
            "<li>选中文件夹后点击「选择文件夹」</li>"
            "</ol>"
            "<div class='warn'><b>注意：</b>如果选中的目录不是有效的 Git 仓库（没有 .git 子目录），系统会弹出警告提示。</div>"
            "<p>打开成功后，将自动切换到工作区视图，文件树和提交历史将加载该仓库的信息。</p>"
        ))
    );

    m_contentMap[QStringLiteral("repo_init")] = wrapHtml(
        QStringLiteral("初始化新仓库"),
        s(QStringLiteral(
            "<ol>"
            "<li>在欢迎页点击<b>「初始化本地仓库」</b>按钮</li>"
            "<li>选择要创建仓库的目标目录</li>"
            "<li>系统执行 <code>git init</code>，在该目录下创建 <code>.git</code> 子目录</li>"
            "</ol>"
            "<p>初始化成功后会自动进入工作区。该目录下的所有文件将处于「未追踪」状态，需要先 <code>git add</code> 然后提交。</p>"
        ))
    );

    m_contentMap[QStringLiteral("repo_clone")] = wrapHtml(
        QStringLiteral("克隆远程仓库"),
        s(QStringLiteral(
            "<ol>"
            "<li>在欢迎页点击<b>「克隆远程仓库」</b>按钮</li>"
            "<li>在弹出的对话框中填写：</li>"
            "<ul>"
            "<li><b>仓库 URL</b> — 远程仓库地址（支持 HTTPS 和 SSH）</li>"
            "<li><b>目标目录</b> — 本地存放位置</li>"
            "</ul>"
            "<li>点击「克隆」，等待完成</li>"
            "</ol>"
            "<div class='tip'>克隆过程中状态栏会显示进度信息。如果网络不稳定或 URL 无效，会提示错误信息。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  文件管理
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("files")] = wrapHtml(
        QStringLiteral("文件管理"),
        s(QStringLiteral(
            "<p>左侧文件树展示仓库中所有文件及其状态，分类显示（头文件/源文件/界面文件/其他）。</p>"
            "<h2>基本操作</h2>"
            "<ul>"
            "<li><b>左键点击文件</b> — 在中间区域预览文件内容或 Diff</li>"
            "<li><b>右键文件</b> — 打开上下文菜单，可查看内容预览</li>"
            "<li><b>双击提交记录</b> — 查看提交详情</li>"
            "</ul>"
            "<h2>状态图标颜色</h2>"
            "<ul>"
            "<li>🟢 绿色 — 已暂存（Added）</li>"
            "<li>🟡 黄色 — 已修改（Modified）</li>"
            "<li>🔴 红色 — 已删除 / 冲突（Deleted / Conflict）</li>"
            "<li>⚪ 灰色 — 未追踪（Untracked）</li>"
            "</ul>"
        ))
    );

    m_contentMap[QStringLiteral("files_status")] = wrapHtml(
        QStringLiteral("文件状态说明"),
        s(QStringLiteral(
            "<p>Git 中每个文件有以下几种状态，在文件树中以不同标识显示：</p>"
            "<table>"
            "<tr><th>状态标识</th><th>含义</th></tr>"
            "<tr><td>M</td><td>已修改（Modified）— 文件被更改但未暂存</td></tr>"
            "<tr><td>U</td><td>未追踪（Untracked）— 新文件，Git 尚未跟踪</td></tr>"
            "<tr><td>A</td><td>已暂存（Added）— 已执行 git add</td></tr>"
            "<tr><td>D</td><td>已删除（Deleted）— 文件被删除</td></tr>"
            "<tr><td>UU</td><td>合并冲突 — 双方都有修改导致冲突</td></tr>"
            "<tr><td>AA</td><td>双方添加冲突</td></tr>"
            "<tr><td>??</td><td>未追踪文件</td></tr>"
            "<tr><td>!!</td><td>被忽略的文件（忽略列表中）</td></tr>"
            "</table>"
            "<div class='tip'>状态标识中第一个字符表示暂存区状态，第二个字符表示工作区状态。例如 <code>M </code> 表示工作区已修改但未暂存。</div>"
        ))
    );

    m_contentMap[QStringLiteral("files_filter")] = wrapHtml(
        QStringLiteral("文件过滤与搜索"),
        s(QStringLiteral(
            "<h2>关键字搜索</h2>"
            "<p>在文件树上方的搜索框中输入关键字，文件树会实时过滤，只显示文件名匹配的文件。</p>"
            "<h2>仅显示变更</h2>"
            "<p>勾选<b>「仅显示变更」</b>复选框后，文件树将隐藏所有未修改的文件，只展示有状态变化的文件。再次取消勾选可恢复显示全部文件。</p>"
            "<h2>自动刷新</h2>"
            "<p>当应用窗口重新获得焦点时，文件状态会自动刷新（300ms 防抖），确保文件状态始终是最新的。</p>"
            "<p>也可以随时点击文件列表底部的<b>「刷新」</b>按钮手动刷新。</p>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  提交更改
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("commit")] = wrapHtml(
        QStringLiteral("提交更改"),
        s(QStringLiteral(
            "<h2>提交流程</h2>"
            "<ol>"
            "<li>确认文件树中列出了你想要提交的变更</li>"
            "<li>在底部的<b>「提交信息输入框」</b>中填写提交说明</li>"
            "<li>点击<b>「提交」</b>按钮（或先点工具条「提交」聚焦输入框）</li>"
            "<li>系统执行 <code>git commit -m &lt;message&gt;</code></li>"
            "</ol>"
            "<h2>暂存变更</h2>"
            "<p>在执行提交前，变更需要先被暂存（<code>git add</code>）。</p>"
            "<ul>"
            "<li>点击文件列表底部的<b>「刷新」</b>按钮，会执行 <code>git add .</code> 暂存所有变更</li>"
            "<li>提交成功后文件树自动刷新，已提交的文件变为干净状态</li>"
            "</ul>"
            "<div class='warn'><b>注意：</b>提交信息不能为空，否则提交会被拒绝。</div>"
            "<div class='tip'>底部会显示未提交文件计数，方便你了解还有多少文件待处理。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  分支操作
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("branch")] = wrapHtml(
        QStringLiteral("分支操作"),
        s(QStringLiteral(
            "<p>点击工具条的<b>「分支」</b>按钮，打开分支管理对话框。</p>"
            "<table>"
            "<tr><th>操作</th><th>说明</th></tr>"
            "<tr><td>创建分支</td><td>输入新分支名称，创建本地分支</td></tr>"
            "<tr><td>切换分支</td><td>选择已有本地分支，切换到目标分支</td></tr>"
            "<tr><td>删除分支</td><td>安全删除本地分支（<code>git branch -d</code>）</td></tr>"
            "<tr><td>查看所有分支</td><td>列出本地和远程分支列表</td></tr>"
            "</table>"
            "<h2>快速切换</h2>"
            "<p>点击顶部标题栏右侧的<b>分支按钮</b>（显示当前分支名），在下拉菜单中直接选择目标分支即可切换，无需打开分支对话框。</p>"
            "<div class='tip'>切换分支后，文件树会自动刷新以反映目标分支的文件状态。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  合并与冲突
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("merge")] = wrapHtml(
        QStringLiteral("合并与冲突"),
        s(QStringLiteral(
            "<p>SmartGit 支持将其他分支合并到当前分支，并在产生冲突时提供 AI 辅助解决。</p>"
            "<h2>合并流程</h2>"
            "<ol>"
            "<li>确保当前工作区干净（没有未提交的修改）</li>"
            "<li>点击工具条<b>「合并」</b>按钮</li>"
            "<li>在弹出的对话框中选择要合并进来的分支</li>"
            "<li>确认后执行 <code>git merge &lt;branch&gt;</code></li>"
            "</ol>"
            "<h2>未完成合并检测</h2>"
            "<p>如果当前存在未完成的合并（检测到 <code>MERGE_HEAD</code>），系统会提示你是否先<b>「中止当前合并」</b>再继续。</p>"
            "<h2>冲突处理</h2>"
            "<p>合并产生冲突时有三种处理方式：</p>"
            "<ul>"
            "<li><b>AI 自动调解</b> — 系统自动分析冲突并生成解决方案</li>"
            "<li><b>手动解决</b> — 直接编辑冲突文件，然后 <code>git add</code> 标记已解决</li>"
            "<li><b>中止合并</b> — 回到合并前的状态</li>"
            "</ul>"
        ))
    );

    m_contentMap[QStringLiteral("merge_branch")] = wrapHtml(
        QStringLiteral("合并分支"),
        s(QStringLiteral(
            "<ol>"
            "<li>检查当前分支和目标分支：打开分支对话框确认你在正确的分支上</li>"
            "<li>点击工具条<b>「合并」</b>按钮</li>"
            "<li>在弹出的<b>合并对话框</b>中选择要合并进来的分支</li>"
            "<li>点击确认后，Git 执行合并操作</li>"
            "</ol>"
            "<div class='warn'><b>提示：</b>如果选择的合并分支就是当前分支，系统会提示「无需合并」。</div>"
            "<p>合并成功后，文件树会自动刷新，提交历史中会增加一条合并提交记录。</p>"
        ))
    );

    m_contentMap[QStringLiteral("merge_conflict")] = wrapHtml(
        QStringLiteral("AI 冲突调解"),
        s(QStringLiteral(
            "<p>SmartGit 集成了 AI 冲突调解功能，可以智能分析冲突并给出解决方案。</p>"
            "<h2>使用方式一：合并时自动触发</h2>"
            "<ol>"
            "<li>执行合并操作后如果检测到冲突，系统会弹窗询问是否使用 AI 调解</li>"
            "<li>选择「是」打开冲突调解对话框</li>"
            "</ol>"
            "<h2>使用方式二：手动触发</h2>"
            "<p>随时点击工具条的<b>「AI 调解」</b>按钮手动启动调解流程（需存在未解决的冲突）。</p>"
            "<h2>调解流程</h2>"
            "<ol>"
            "<li><b>阶段一</b>：在输入框中描述合并意图（如「保留两个版本的改动」），点击<b>「开始分析」</b></li>"
            "<li>AI 会自动分析每个冲突块的 <code>ours</code>（当前分支）和 <code>theirs</code>（合并分支）内容</li>"
            "<li><b>阶段二</b>：AI 为每个冲突块生成解决方案代码和理由说明</li>"
            "<li>你可以逐块<b>接受/拒绝</b>，也可以一键<b>「全部接受」</b></li>"
            "<li>点击<b>「应用」</b>将解决方案写入文件并执行 <code>git add</code></li>"
            "</ol>"
            "<div class='tip'>AI 调解让计算机自动处理繁琐的合并冲突，你只需审核 AI 给出的方案是否正确即可。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  远程仓库
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("remote")] = wrapHtml(
        QStringLiteral("远程仓库"),
        s(QStringLiteral(
            "<p>点击工具条的<b>「远端」</b>按钮，打开远程仓库管理对话框，支持：</p>"
            "<ul>"
            "<li><b>添加远程</b> — 添加新的远端仓库（<code>git remote add &lt;name&gt; &lt;url&gt;</code>）</li>"
            "<li><b>删除远程</b> — 删除已有远端仓库</li>"
            "<li><b>查看列表</b> — 列出所有远端，显示 fetch/push URL</li>"
            "</ul>"
            "<h2>拉取请求（PR/MR）</h2>"
            "<p>点击工具条<b>「拉取请求」</b>按钮，自动打开远程仓库托管平台的网页（GitHub / GitLab），方便直接创建 Pull Request 或 Merge Request。</p>"
        ))
    );

    m_contentMap[QStringLiteral("remote_push")] = wrapHtml(
        QStringLiteral("推送 (Push)"),
        s(QStringLiteral(
            "<ol>"
            "<li>点击工具条<b>「推送」</b>按钮</li>"
            "<li>如果配置了多个远程仓库，需要选择推送目标</li>"
            "<li>输入推送目标分支名（默认当前分支，也可以输入新名称创建新分支）</li>"
            "<li>系统执行 <code>git push &lt;remote&gt; &lt;branch&gt;</code></li>"
            "</ol>"
            "<div class='warn'>如果输入的目标分支名和当前分支不同，系统会自动创建本地新分支并切换到该分支再推送。</div>"
            "<p>推送新分支时会自动设置上游跟踪，后续可以直接使用「拉取」按钮。</p>"
        ))
    );

    m_contentMap[QStringLiteral("remote_pull")] = wrapHtml(
        QStringLiteral("拉取 (Pull)"),
        s(QStringLiteral(
            "<ol>"
            "<li>点击工具条<b>「拉取」</b>按钮</li>"
            "<li>系统自动识别当前分支的上游跟踪分支</li>"
            "<li>执行 <code>git pull</code> 从远程获取并合并最新更改</li>"
            "</ol>"
            "<p>如果拉取产生冲突，会引导你进入冲突解决流程。</p>"
            "<div class='warn'>如果当前没有配置上游跟踪分支，需要先通过「推送」或「远端」设置上游分支。</div>"
        ))
    );

    m_contentMap[QStringLiteral("remote_fetch")] = wrapHtml(
        QStringLiteral("抓取 (Fetch)"),
        s(QStringLiteral(
            "<ol>"
            "<li>点击工具条<b>「抓取」</b>按钮</li>"
            "<li>选择远程仓库（如果配置了多个）</li>"
            "<li>系统执行 <code>git fetch &lt;remote&gt;</code> 同步远端信息</li>"
            "</ol>"
            "<div class='tip'>与 Pull 不同，Fetch 只获取远端信息但不合并到当前分支，是一种安全的同步方式。你可以查看远端分支的变化后再决定是否合并。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  AI 智能功能
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("ai")] = wrapHtml(
        QStringLiteral("AI 智能功能"),
        s(QStringLiteral(
            "<p>SmartGit 集成了多项 AI 功能，覆盖代码审查、冲突解决、语义分析和自然语言操作 Git。</p>"
            "<div class='warn'><b>前置条件：</b>使用 AI 功能前需要先在「设置 → AI 设置」中完成 API 配置。</div>"
            "<h2>功能概览</h2>"
            "<table>"
            "<tr><th>功能</th><th>说明</th></tr>"
            "<tr><td>AI 对话</td><td>用自然语言告诉 AI 你想做什么 Git 操作，AI 自动执行</td></tr>"
            "<tr><td>AI 代码审查</td><td>自动审查当前所有变更文件的潜在问题</td></tr>"
            "<tr><td>AI 语义 Diff</td><td>理解代码变更的意图和影响，而非逐行对比</td></tr>"
            "<tr><td>AI 冲突调解</td><td>智能分析合并冲突并给出解决方案</td></tr>"
            "</table>"
            "<p>AI 功能兼容任何 OpenAI Chat Completions API 格式的服务。</p>"
        ))
    );

    m_contentMap[QStringLiteral("ai_setup")] = wrapHtml(
        QStringLiteral("配置 AI"),
        s(QStringLiteral(
            "<p>点击顶部标题栏右侧的<b>设置按钮（⚙）</b>，选择<b>「AI 设置」</b>，填写以下信息：</p>"
            "<table>"
            "<tr><th>配置项</th><th>说明</th></tr>"
            "<tr><td>API 地址</td><td>LLM 服务的完整 URL（如 https://api.openai.com/v1/chat/completions）</td></tr>"
            "<tr><td>API Key</td><td>认证密钥，需要保密</td></tr>"
            "<tr><td>模型名称</td><td>使用的 AI 模型（如 gpt-4o、deepseek-chat、claude-sonnet-4 等）</td></tr>"
            "<tr><td>超时时间</td><td>AI 请求超时秒数，默认 30 秒</td></tr>"
            "</table>"
            "<p>配置完成后点击「保存」，设置会通过 QSettings 持久化到本地。</p>"
            "<div class='warn'>API Key 存储在本地配置中，请注意保护。</div>"
        ))
    );

    m_contentMap[QStringLiteral("ai_chat")] = wrapHtml(
        QStringLiteral("AI 对话 — 自然语言操作 Git"),
        s(QStringLiteral(
            "<p>这是最强大的 AI 功能！你可以用<b>自然语言</b>告诉 AI 你想做什么，AI 会自动转换为 Git 命令并执行。</p>"
            "<h2>使用方式</h2>"
            "<ol>"
            "<li>点击工具条的<b>「AI 对话」</b>按钮</li>"
            "<li>在对话框底部的输入框中输入你的需求</li>"
            "<li>点击发送或按回车</li>"
            "</ol>"
            "<h2>输入示例</h2>"
            "<table>"
            "<tr><th>你的输入</th><th>AI 执行的操作</th></tr>"
            "<tr><td>帮我把 main 分支合并进来</td><td><code>git merge main</code></td></tr>"
            "<tr><td>撤销上一次提交</td><td><code>git reset --soft HEAD~1</code>（需要确认）</td></tr>"
            "<tr><td>查看最近的提交历史</td><td><code>git log --oneline -10</code></td></tr>"
            "<tr><td>把当前修改暂存起来</td><td><code>git stash push</code></td></tr>"
            "<tr><td>推送到 origin</td><td><code>git push origin &lt;当前分支&gt;</code></td></tr>"
            "<tr><td>创建一个新分支并切换过去</td><td><code>git checkout -b &lt;新分支名&gt;</code></td></tr>"
            "</table>"
            "<h2>安全机制</h2>"
            "<ul>"
            "<li>危险操作（如 <code>reset</code>、<code>push --force</code> 等）会要求二次确认</li>"
            "<li>AI 会先解释它打算做什么，你确认后才执行</li>"
            "<li>对话历史会保留最近 20 条记录，方便回溯</li>"
            "</ul>"
        ))
    );

    m_contentMap[QStringLiteral("ai_review")] = wrapHtml(
        QStringLiteral("AI 代码审查"),
        s(QStringLiteral(
            "<p>点击工具条的<b>「AI 审查」</b>按钮，自动对当前所有变更文件进行代码审查。</p>"
            "<h2>审查维度</h2>"
            "<ul>"
            "<li><b>遗留调试代码</b> — TODO、FIXME、注释掉的代码等</li>"
            "<li><b>安全风险</b> — 硬编码密码、SQL 注入等</li>"
            "<li><b>逻辑错误</b> — 空指针、数组越界等</li>"
            "<li><b>性能问题</b> — 不必要的计算、内存泄漏等</li>"
            "<li><b>代码风格</b> — 命名规范、代码格式等</li>"
            "</ul>"
            "<h2>结果展示</h2>"
            "<p>审查结果按严重程度分级：</p>"
            "<ul>"
            "<li><b>[CRITICAL]</b> — 严重问题，建议立即修复</li>"
            "<li><b>[WARNING]</b> — 警告，需要注意</li>"
            "<li><b>[SUGGESTION]</b> — 建议性意见</li>"
            "</ul>"
            "<div class='tip'>审查范围是当前所有有变更的文件，如果没有变更文件，AI 会提示「没有变更文件可供审查」。</div>"
        ))
    );

    m_contentMap[QStringLiteral("ai_semantic")] = wrapHtml(
        QStringLiteral("AI 语义 Diff"),
        s(QStringLiteral(
            "<p>不同于传统的逐行对比（行级 Diff），语义 Diff 关注代码变更的<b>意图和影响</b>。</p>"
            "<h2>使用方式</h2>"
            "<ol>"
            "<li>在左侧文件树中选中一个有变更的文件</li>"
            "<li>点击工具条的<b>「AI 语义」</b>按钮</li>"
            "<li>AI 会分析变更返回语义分析报告</li>"
            "</ol>"
            "<h2>分析结果</h2>"
            "<table>"
            "<tr><th>维度</th><th>说明</th></tr>"
            "<tr><td>核心意图</td><td>一句话总结这次改动的目的（≤50 字）</td></tr>"
            "<tr><td>意图分析</td><td>详细分析做了什么、为什么改、解决了什么</td></tr>"
            "<tr><td>关键变更点</td><td>列出具体的变更要点</td></tr>"
            "<tr><td>影响评估</td><td>分析影响哪些下游模块、潜在风险</td></tr>"
            "<tr><td>Review 建议</td><td>具体的 Code Review 改进建议</td></tr>"
            "</table>"
            "<div class='warn'><b>注意：</b>语义 Diff 只对有变更的文件有意义。如果选中的文件没有变更，AI 会提示「该文件没有变更」。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  提交历史与图谱
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("history")] = wrapHtml(
        QStringLiteral("提交历史与图谱"),
        s(QStringLiteral(
            "<p>进入工作区后，右侧面板自动加载当前分支的提交历史（最近 50 条），以 VSCode 风格的图谱形式呈现。</p>"
            "<h2>显示内容</h2>"
            "<ul>"
            "<li><b>提交图节点和连线</b> — 不同分支用不同颜色的线条连接</li>"
            "<li><b>提交哈希</b> — 短 Hash（7 位）</li>"
            "<li><b>作者和日期</b> — 提交人和相对时间</li>"
            "<li><b>提交信息</b> — 提交说明的第一行</li>"
            "<li><b>分支/标签引用</b> — 显示为彩色胶囊标签</li>"
            "</ul>"
            "<h2>交互操作</h2>"
            "<ul>"
            "<li><b>双击提交记录</b> — 查看提交的详细信息和文件变更</li>"
            "<li><b>右键提交记录</b> — 打开上下文菜单，可查看提交 Diff</li>"
            "<li><b>悬停</b> — 高亮当前行</li>"
            "</ul>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  其他功能
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("misc")] = wrapHtml(
        QStringLiteral("其他功能"),
        s(QStringLiteral(
            "<p>SmartGit 还提供了以下实用功能：</p>"
            "<ul>"
            "<li><b>Stash 贮藏</b> — 暂存工作区修改，稍后恢复</li>"
            "<li><b>撤销操作</b> — 撤销上次提交或重置文件</li>"
            "<li><b>标签管理</b> — 创建和管理标签</li>"
            "<li><b>背景设置</b> — 自定义应用背景</li>"
            "</ul>"
        ))
    );

    m_contentMap[QStringLiteral("misc_stash")] = wrapHtml(
        QStringLiteral("Stash 贮藏"),
        s(QStringLiteral(
            "<p>Stash（贮藏）可以临时保存工作区的修改，让你在不提交的情况下切换分支或做其他操作，之后再恢复。</p>"
            "<h2>操作说明</h2>"
            "<ul>"
            "<li><b>暂存修改</b> — 将当前工作区修改放入 Stash 栈中</li>"
            "<li><b>弹出 Stash</b> — 恢复最近一次暂存的修改</li>"
            "<li><b>查看列表</b> — 列出所有 Stash 记录</li>"
            "</ul>"
        ))
    );

    m_contentMap[QStringLiteral("misc_undo")] = wrapHtml(
        QStringLiteral("撤销操作"),
        s(QStringLiteral(
            "<p>点击工具条的<b>「撤销」</b>按钮，提供两个安全选项：</p>"
            "<table>"
            "<tr><th>操作</th><th>说明</th></tr>"
            "<tr><td>撤销上次提交</td><td>执行 <code>git reset --soft HEAD~1</code>，撤销提交但保留工作区修改</td></tr>"
            "<tr><td>重置文件</td><td>将文件恢复到最近一次提交的状态</td></tr>"
            "</table>"
            "<div class='warn'>撤销操作会修改提交历史，请谨慎使用。如果有疑问，可以先使用「AI 对话」询问。</div>"
        ))
    );

    m_contentMap[QStringLiteral("misc_tags")] = wrapHtml(
        QStringLiteral("标签管理"),
        s(QStringLiteral(
            "<p>点击工具条的<b>「标签」</b>按钮，创建和管理标签。</p>"
            "<ul>"
            "<li><b>创建标签</b> — 为当前提交创建标签（支持轻量标签和附注标签）</li>"
            "<li><b>查看标签</b> — 列出仓库中所有标签</li>"
            "<li><b>删除标签</b> — 删除不需要的标签</li>"
            "</ul>"
            "<p>标签通常用于标记发布版本（如 v1.0.0、v2.3.1 等）</p>"
        ))
    );

    m_contentMap[QStringLiteral("misc_bg")] = wrapHtml(
        QStringLiteral("背景设置"),
        s(QStringLiteral(
            "<p>点击顶部设置按钮（⚙）→ <b>「背景设置」</b>，可以自定义应用的工作区背景图片。</p>"
            "<ul>"
            "<li>支持选择本地图片作为背景</li>"
            "<li>支持多种填充模式（铺满、适配、居中、平铺）</li>"
            "<li>背景图片设置会持久化保存</li>"
            "</ul>"
            "<div class='tip'>选择一个淡色或半透明的背景图片效果更好，不影响文件树和文字的可读性。</div>"
        ))
    );

    // ──────────────────────────────────────────────────────────
    //  常见问题
    // ──────────────────────────────────────────────────────────
    m_contentMap[QStringLiteral("faq")] = wrapHtml(
        QStringLiteral("常见问题"),
        s(QStringLiteral(
            "<h2>Q1: 提示「不是有效 Git 仓库」？</h2>"
            "<p>确保打开的目录包含 <code>.git</code> 子目录。如果确实是 Git 仓库，可能是 <code>.git</code> 被误删了。</p>"
            "<h2>Q2: AI 功能没反应？</h2>"
            "<ol>"
            "<li>检查 AI 配置是否正确（API URL、Key、模型名）</li>"
            "<li>检查网络连接是否能访问 API 地址</li>"
            "<li>查看 AI 超时时间是否设置过短</li>"
            "<li>确保模型名称在 API 服务中有效</li>"
            "</ol>"
            "<h2>Q3: 合并冲突怎么处理？</h2>"
            "<p>三种方式：</p>"
            "<ol>"
            "<li><b>AI 自动调解</b> — AI 分析冲突并生成方案（推荐）</li>"
            "<li><b>手动解决</b> — 直接编辑冲突文件，保存后 <code>git add</code></li>"
            "<li><b>中止合并</b> — 点击「中止合并」回到合并前状态</li>"
            "</ol>"
            "<h2>Q4: 如何撤销上次提交？</h2>"
            "<p>点击工具条<b>「撤销」</b>按钮，选择<b>「撤销上次提交」</b>。这会执行 <code>git reset --soft HEAD~1</code>，撤销提交但保留工作区的修改。</p>"
            "<h2>Q5: 推送被拒绝怎么办？</h2>"
            "<ul>"
            "<li><b>远程有新提交</b> — 先执行「拉取」合并远程更改再推送</li>"
            "<li><b>权限不足</b> — 检查远程仓库的访问权限</li>"
            "<li><b>分支保护</b> — 如果远程分支受保护，需要通过 PR/MR 流程提交</li>"
            "</ul>"
            "<h2>Q6: 从哪里可以查看这个帮助文档？</h2>"
            "<p>点击顶部设置按钮（⚙）→ <b>「使用文档」</b>，即可随时打开查阅。</p>"
        ))
    );
}
