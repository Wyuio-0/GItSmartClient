#ifndef CONFLICT_RESOLVE_DIALOG_H
#define CONFLICT_RESOLVE_DIALOG_H

#include <QDialog>
#include <QPushButton>
#include <QVector>

#include "conflict_resolver.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class ConflictResolveDialog;
}
QT_END_NAMESPACE

class QLabel;
class QStackedWidget;
class QTextEdit;
class QVBoxLayout;
class QScrollArea;

class ConflictResolveDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ConflictResolveDialog(const QString &repoPath,
                                    const QString &mergeTarget,
                                    QWidget *parent = nullptr);
    ~ConflictResolveDialog();

    // 返回用户确认要应用的 resolution（只包含 accepted=true 的项）
    QVector<ConflictResolution> acceptedResolutions() const;

private slots:
    void onAnalyzeClicked();
    void onAcceptAllClicked();
    void onApplyClicked();
    void updateApplyButton();

private:
    void setupPhaseOne();
    void setupPhaseTwo();
    void buildResultsUI();

    Ui::ConflictResolveDialog *ui;
    QString m_repoPath;
    QString m_mergeTarget;  // 被合并的分支名（用于显示）
    QVector<ConflictFile> m_conflictFiles;
    QVector<ConflictResolution> m_resolutions;

    // Phase 1 widgets
    QTextEdit *m_intentEdit;

    // Phase 2 widgets
    QWidget *m_resultsContainer;
    QVBoxLayout *m_resultsLayout;
    QPushButton *m_applyButton;
};

#endif // CONFLICT_RESOLVE_DIALOG_H
