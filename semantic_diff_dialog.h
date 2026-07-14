#ifndef SEMANTIC_DIFF_DIALOG_H
#define SEMANTIC_DIFF_DIALOG_H

#include "semantic_diff.h"

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>

class SemanticDiffDialog : public QDialog
{
    Q_OBJECT

public:
    /// @param filePath    文件相对路径
    /// @param diffContent  git diff 文本（可为空，为空时对话框内自行读取文件内容）
    /// @param repoPath    仓库路径
    /// @param parent
    explicit SemanticDiffDialog(const QString &filePath,
                                const QString &diffContent,
                                const QString &repoPath,
                                QWidget *parent = nullptr);

private:
    void performAnalysis();
    void renderResult(const SemanticDiffResult &result);
    QString buildResultHtml(const SemanticDiffResult &result) const;

    QString m_filePath;
    QString m_diffContent;
    QString m_repoPath;

    QLabel *m_titleLabel;
    QLabel *m_statusLabel;
    QTextEdit *m_resultView;
    QPushButton *m_refreshBtn;
    QPushButton *m_closeBtn;
};

#endif // SEMANTIC_DIFF_DIALOG_H
