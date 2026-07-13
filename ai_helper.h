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

// timeoutMs: 网络传输超时（毫秒）。默认 30000，与历史行为一致。
QString askAI(const QString &apiUrl,
              const QString &apiKey,
              const QString &model,
              const QString &message,
              int timeoutMs = 30000);

// ── 获取文件 diff / 内容 ──
// repoPath: 仓库根目录；filePath: 相对路径
QString getFileDiff(const QString &repoPath, const QString &filePath);

#endif // AI_HELPER_H
