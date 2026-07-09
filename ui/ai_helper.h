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

// ── 获取文件 diff 接口 ──
// 当前返回空，等 B/C 同学接入真实 Git 后实现
QString getFileDiff(const QString &filePath);

#endif // AI_HELPER_H
