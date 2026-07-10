#ifndef AI_HELPER_H
#define AI_HELPER_H

#include <QString>
#include <QStringList>

void saveAIConfig(const QString &apiUrl, const QString &apiKey,
                  const QString &model, int timeout);

QString getAIApiUrl();
QString getAIApiKey();
QString getAIModel();
int     getAITimeout();

QString askAI(const QString &apiUrl,
              const QString &apiKey,
              const QString &model,
              const QString &message);

// ── 获取文件 diff / 内容 ──
// repoPath: 仓库根目录；filePath: 相对路径
QString getFileDiff(const QString &repoPath, const QString &filePath);

#endif // AI_HELPER_H
