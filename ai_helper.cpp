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

    // 2) diff 为空（新文件 / 未跟踪 / 无修改），直接读文件内容
    const QString fullPath = repoPath + QStringLiteral("/") + filePath;
    QFile file(fullPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString content = QString::fromUtf8(file.readAll());
        file.close();
        // 限制长度避免 prompt 过大
        if (content.size() > 8000)
            content = content.left(8000) + QStringLiteral("\n... (截断)");
        return content;
    }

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
