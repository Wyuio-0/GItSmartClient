#include "ai_helper.h"
#include "gitservice.h"

#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QEventLoop>
#include <QSettings>
#include <QUrl>

namespace {
constexpr const char *kSettingsGroup = "AI";
}

void saveAIConfig(const QString &apiUrl, const QString &apiKey,
                  const QString &model, int timeout)
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    settings.setValue(QStringLiteral("apiUrl"),   apiUrl);
    settings.setValue(QStringLiteral("apiKey"),   apiKey);
    settings.setValue(QStringLiteral("model"),    model);
    settings.setValue(QStringLiteral("timeout"),  timeout);
    settings.endGroup();
    settings.sync();
}

QString getAIApiUrl()
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    return settings.value(QStringLiteral("apiUrl")).toString();
}

QString getAIApiKey()
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    return settings.value(QStringLiteral("apiKey")).toString();
}

QString getAIModel()
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    return settings.value(QStringLiteral("model")).toString();
}

int getAITimeout()
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    return settings.value(QStringLiteral("timeout"), 30).toInt();
}

// ════════════════════════════════════════════════════════════════════════
//  getFileDiff — 获取文件 diff 或内容
// ════════════════════════════════════════════════════════════════════════

QString getFileDiff(const QString &repoPath, const QString &filePath)
{
    if (repoPath.isEmpty() || filePath.isEmpty())
        return {};

    // 1) 尝试 git diff（已跟踪且有修改的文件）
    GitService::Result diffResult = GitService::runGitCommand(
        repoPath,
        {QStringLiteral("diff"), QStringLiteral("-U5"), QStringLiteral("--"), filePath},
        10000);

    if (diffResult.success && !diffResult.standardOutput.trimmed().isEmpty())
        return diffResult.standardOutput;

    // 2) diff 为空 → 无变更，不 fallback 读文件内容
    //    语义 Diff 分析的是 diff，对无变更文件没有意义
    return {};
}

QString askAI(const QString &apiUrl,
              const QString &apiKey,
              const QString &model,
              const QString &message,
              int timeoutMs)
{
    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = message;

    QJsonArray messages;
    messages.append(userMsg);

    QJsonObject body;
    body["model"] = model;
    body["messages"] = messages;

    QByteArray requestData = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkRequest request{QUrl(apiUrl)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());
    request.setTransferTimeout(timeoutMs > 0 ? timeoutMs : 30000);

    QNetworkAccessManager manager;
    QNetworkReply *reply = manager.post(request, requestData);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (reply->error() != QNetworkReply::NoError) {
        return {};
    }

    QByteArray responseData = reply->readAll();

    QJsonDocument doc = QJsonDocument::fromJson(responseData);
    if (doc.isNull() || !doc.isObject()) {
        return {};
    }

    QJsonArray choices = doc.object()["choices"].toArray();
    if (choices.isEmpty()) {
        return {};
    }

    return choices[0].toObject()["message"].toObject()["content"].toString().trimmed();
}
