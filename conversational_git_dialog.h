#ifndef CONVERSATIONAL_GIT_DIALOG_H
#define CONVERSATIONAL_GIT_DIALOG_H

#include "conversational_git.h"

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

class ConversationalGitDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ConversationalGitDialog(const QString &repoPath, QWidget *parent = nullptr);

private slots:
    void onSendClicked();
    void onInputReturnPressed();

private:
    void appendMessage(const QString &sender, const QString &text,
                       const QString &bgColor);
    void appendPlanCard(const AIGitPlan &plan);
    void showThinking();
    void removeThinking();
    void processAIResponse(const QString &rawResponse);
    void executePlan(const AIGitPlan &plan);
    void appendRecoveryCard(const QString &remote, const QString &branch);

    QString m_repoPath;

    // 对话历史：每行 "角色: 内容"，保留最近 20 条
    QStringList m_chatHistory;

    // UI elements
    QScrollArea *m_scrollArea;
    QWidget *m_chatContainer;
    QVBoxLayout *m_chatLayout;
    QLineEdit *m_inputEdit;
    QPushButton *m_sendBtn;
    QLabel *m_thinkingLabel;
};

#endif // CONVERSATIONAL_GIT_DIALOG_H
