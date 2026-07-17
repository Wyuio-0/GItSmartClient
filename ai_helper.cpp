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

#ifdef Q_OS_WIN
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <wincrypt.h>
#  pragma comment(lib, "crypt32")
#endif

namespace {
constexpr const char *kSettingsGroup = "AI";

// ── DPAPI 加密/解密（仅 Windows）──────────────────────────────────
// 使用当前用户的登录凭据加密，只有同一机器同一用户才能解密。
// 加密后的二进制数据用 Base64 编码存储，前缀 "!ENC!" 标记已加密。

constexpr const char *kEncryptedPrefix = "!ENC!";

#ifdef Q_OS_WIN
QByteArray dpapiProtect(const QByteArray &plain)
{
    DATA_BLOB in;
    in.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plain.constData()));
    in.cbData = static_cast<DWORD>(plain.size());

    DATA_BLOB out;
    SecureZeroMemory(&out, sizeof(out));

    if (!CryptProtectData(&in, L"GitSmartClient-ApiKey", nullptr,
                          nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};

    QByteArray result(reinterpret_cast<const char *>(out.pbData),
                      static_cast<int>(out.cbData));
    LocalFree(out.pbData);
    return result;
}

QByteArray dpapiUnprotect(const QByteArray &cipher)
{
    DATA_BLOB in;
    in.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(cipher.constData()));
    in.cbData = static_cast<DWORD>(cipher.size());

    DATA_BLOB out;
    SecureZeroMemory(&out, sizeof(out));

    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};

    QByteArray result(reinterpret_cast<const char *>(out.pbData),
                      static_cast<int>(out.cbData));
    LocalFree(out.pbData);
    return result;
}
#endif // Q_OS_WIN

// 加密 API Key：Windows 用 DPAPI，其他平台明文（base64 打一层掩护）。
QString encryptApiKey(const QString &plainKey)
{
    if (plainKey.isEmpty())
        return {};
#ifdef Q_OS_WIN
    const QByteArray cipher = dpapiProtect(plainKey.toUtf8());
    if (!cipher.isEmpty())
        return QLatin1String(kEncryptedPrefix) + QString::fromLatin1(cipher.toBase64());
#endif
    // 非 Windows 回退：base64 编码（非加密，仅避免明文直接暴露）
    return QLatin1String(kEncryptedPrefix) + QString::fromLatin1(plainKey.toUtf8().toBase64());
}

// 解密 API Key：自动识别是否已加密。
QString decryptApiKey(const QString &stored)
{
    if (stored.isEmpty())
        return {};
    if (!stored.startsWith(QLatin1String(kEncryptedPrefix))) {
        // 旧版明文数据 — 兼容过渡，保存时会自动升级为加密。
        return stored;
    }
    const QString payload = stored.mid(QString::fromLatin1(kEncryptedPrefix).size());
#ifdef Q_OS_WIN
    const QByteArray raw = QByteArray::fromBase64(payload.toLatin1());
    const QByteArray plain = dpapiUnprotect(raw);
    if (!plain.isEmpty())
        return QString::fromUtf8(plain);
    // 解密失败（可能迁移了用户或机器），尝试当作非加密 base64 解码。
#endif
    return QString::fromUtf8(QByteArray::fromBase64(payload.toLatin1()));
}

} // namespace

void saveAIConfig(const QString &apiUrl, const QString &apiKey,
                  const QString &model, int timeout)
{
    QSettings settings(QStringLiteral("GitSmartClient"), QStringLiteral("GitUI"));
    settings.beginGroup(QLatin1String(kSettingsGroup));
    settings.setValue(QStringLiteral("apiUrl"),   apiUrl);
    settings.setValue(QStringLiteral("apiKey"),   encryptApiKey(apiKey));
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
    return decryptApiKey(settings.value(QStringLiteral("apiKey")).toString());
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
