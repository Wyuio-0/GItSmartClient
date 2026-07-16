#ifndef GITSETUPDIALOG_H
#define GITSETUPDIALOG_H

#include <QDialog>

class QLabel;
class QPushButton;

/// 检测 Git 是否安装，未安装时弹出引导对话框。
/// 两种模式：
///   - Startup（启动检测）：Git 未安装时弹出，用户必须安装才能正常使用。
///   - Warning（操作检测）：执行 Git 操作时未检测到 Git，提示用户安装或跳过。
class GitSetupDialog : public QDialog
{
    Q_OBJECT
public:
    enum Mode {
        Startup,   // 启动检测 — 必须安装才能继续
        Warning    // 操作检测 — 可跳过继续
    };

    explicit GitSetupDialog(Mode mode, QWidget *parent = nullptr);

    /// 用户是否已确认安装了 Git（点击了"重新检测"并通过）
    bool isGitReady() const { return m_gitReady; }

private:
    void checkGitAndProceed();

    Mode m_mode;
    bool m_gitReady = false;

    QLabel *m_iconLabel = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_descLabel = nullptr;
    QPushButton *m_downloadBtn = nullptr;
    QPushButton *m_retryBtn = nullptr;
    QPushButton *m_actionBtn = nullptr;
};

#endif // GITSETUPDIALOG_H
