#include "ai_helper.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QEventLoop>
#include <QUrl>

static QString g_apiUrl;
static QString g_apiKey;
static QString g_model;
static int     g_timeout = 30;

void saveAIConfig(const QString &apiUrl, const QString &apiKey,
                  const QString &model, int timeout)
{
    g_apiUrl   = apiUrl;
    g_apiKey   = apiKey;
    g_model    = model;
    g_timeout  = timeout;
}

QString getAIApiUrl()   { return g_apiUrl; }
QString getAIApiKey()   { return g_apiKey; }
QString getAIModel()    { return g_model; }
int     getAITimeout()  { return g_timeout; }

// ════════════════════════════════════════════════════════════════════════
//  getFileDiff — 获取文件 diff
//  接口已定好，B/C 同学接入真实 Git 后填充实现
//  当前返回空字符串
// ════════════════════════════════════════════════════════════════════════

QString getFileDiff(const QString &filePath)
{
    Q_UNUSED(filePath);
    // TODO: 接入 libgit2 后返回真实 git diff
    // 示例: return GitBackend::getWorkingDirDiff(filePath);
    return {};
}

QString askAI(const QString &apiUrl,
              const QString &apiKey,
              const QString &model,
              const QString &message)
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
    request.setTransferTimeout(30000);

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
