#ifndef SEMANTIC_DIFF_DIALOG_H
#define SEMANTIC_DIFF_DIALOG_H

#include "semantic_diff.h"

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

class SemanticDiffDialog : public QDialog
{
    Q_OBJECT

public:
    /// @param filePath    文件相对路径
    /// @param diffContent  git diff 文本（可为空，对话框内自行读取文件内容）
    /// @param repoPath    仓库路径
    /// @param parent
    explicit SemanticDiffDialog(const QString &filePath,
                                const QString &diffContent,
                                const QString &repoPath,
                                QWidget *parent = nullptr);

private:
    void performAnalysis();
    void renderResult(const SemanticDiffResult &result);
    void appendCard(const QString &title, const QString &icon,
                    const QString &bodyHtml, const QString &accentColor,
                    bool isWarning = false);

    /// 移除末尾占位伸缩项，在添加新卡片前调用
    void removeTrailingStretch();

    QString m_filePath;
    QString m_diffContent;
    QString m_repoPath;

    QLabel *m_statusLabel;
    QScrollArea *m_scrollArea;
    QWidget *m_chatContainer;
    QVBoxLayout *m_chatLayout;
    QPushButton *m_refreshBtn;
};

#endif // SEMANTIC_DIFF_DIALOG_H
