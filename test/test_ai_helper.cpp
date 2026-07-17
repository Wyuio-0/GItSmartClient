#include <QtTest>
#include <QSettings>
#include <QMap>
#include <QVariant>

#include "ai_helper.h"

// ══════════════════════════════════════════════════════════════════════
//  测试 ai_helper 模块
//
//  覆盖范围：
//    - saveAIConfig / getAIApiUrl / getAIApiKey / getAIModel / getAITimeout
//    - encryptApiKey / decryptApiKey（通过 save→get 往返测试间接覆盖）
//    - 旧版明文兼容（未加密的 API Key 仍可读取）
//    - getFileDiff 空路径提前返回
//    - 默认值
// ══════════════════════════════════════════════════════════════════════

class TestAiHelper : public QObject
{
    Q_OBJECT

    /// 保存测试前的用户设置，cleanupTestCase 中恢复
    QMap<QString, QVariant> m_savedSettings;

    /// AI 组键名常量
    static constexpr const char *kGroup    = "AI";
    static constexpr const char *kKeyUrl   = "apiUrl";
    static constexpr const char *kKeyKey   = "apiKey";
    static constexpr const char *kKeyModel = "model";
    static constexpr const char *kKeyTimeout = "timeout";
    static constexpr const char *kOrg     = "GitSmartClient";
    static constexpr const char *kApp     = "GitUI";

private slots:
    void initTestCase()
    {
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        for (const QString &key : settings.childKeys()) {
            m_savedSettings[key] = settings.value(key);
        }
        settings.endGroup();
    }

    void cleanup()
    {
        // 每个测试执行前清空 AI 组，避免跨测试污染
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        settings.remove(QString());
        settings.endGroup();
    }

    void cleanupTestCase()
    {
        // 恢复用户原始设置
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        settings.remove(QString());
        for (auto it = m_savedSettings.cbegin(); it != m_savedSettings.cend(); ++it) {
            settings.setValue(it.key(), it.value());
        }
        settings.endGroup();
        settings.sync();
    }

    // ────────────────────────────────────────────────────────────────
    //  saveAIConfig + getter 往返测试
    // ────────────────────────────────────────────────────────────────

    void testSaveAndGetAllFields()
    {
        const QString url   = QStringLiteral("https://api.openai.com/v1/chat/completions");
        const QString key   = QStringLiteral("sk-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
        const QString model = QStringLiteral("gpt-4o");
        const int     timeout = 120;

        saveAIConfig(url, key, model, timeout);

        QCOMPARE(getAIApiUrl(),   url);
        QCOMPARE(getAIApiKey(),   key);    // 解密后应与原始 key 一致
        QCOMPARE(getAIModel(),    model);
        QCOMPARE(getAITimeout(),  timeout);
    }

    void testSaveAndGetKeyChinese()
    {
        // 中文 API Key 的加密和解密
        const QString url   = QStringLiteral("https://api.example.com");
        const QString key   = QStringLiteral("这是中文API密钥_测试数据!@#$%");
        const QString model = QStringLiteral("deepseek-chat");

        saveAIConfig(url, key, model, 60);

        QCOMPARE(getAIApiKey(), key);
    }

    void testSaveAndGetKeySpecialChars()
    {
        // 特殊字符：空格、换行、Unicode 符号
        const QString key = QStringLiteral(" sk-abc 123 \n\t\r 🤖 ~!@#$%^&*()_+-=[]{}|;':\",./<>? ");

        saveAIConfig(QStringLiteral("url"), key, QStringLiteral("model"), 30);

        QCOMPARE(getAIApiKey(), key);
    }

    void testSaveAndGetVeryLongKey()
    {
        // 超长 API Key（模拟某些服务返回的很长的 token）
        const QString key(10000, QLatin1Char('x'));

        saveAIConfig(QStringLiteral("url"), key, QStringLiteral("model"), 30);

        QCOMPARE(getAIApiKey(), key);
    }

    void testSaveAndGetEmptyKey()
    {
        saveAIConfig(QStringLiteral("url"), QString(), QStringLiteral("model"), 30);

        QVERIFY(getAIApiKey().isEmpty());
    }

    void testSaveAndGetEmptyUrl()
    {
        saveAIConfig(QString(), QStringLiteral("key"), QStringLiteral("model"), 30);

        QVERIFY(getAIApiUrl().isEmpty());
    }

    void testSaveAndGetEmptyModel()
    {
        saveAIConfig(QStringLiteral("url"), QStringLiteral("key"), QString(), 30);

        QVERIFY(getAIModel().isEmpty());
    }

    // ────────────────────────────────────────────────────────────────
    //  timeout 边界
    // ────────────────────────────────────────────────────────────────

    void testSaveAndGetZeroTimeout()
    {
        saveAIConfig(QStringLiteral("url"), QStringLiteral("key"),
                     QStringLiteral("model"), 0);
        QCOMPARE(getAITimeout(), 0);
    }

    void testSaveAndGetMaxTimeout()
    {
        saveAIConfig(QStringLiteral("url"), QStringLiteral("key"),
                     QStringLiteral("model"), 999999);
        QCOMPARE(getAITimeout(), 999999);
    }

    void testSaveAndGetNegativeTimeout()
    {
        saveAIConfig(QStringLiteral("url"), QStringLiteral("key"),
                     QStringLiteral("model"), -1);
        // 负值可能被 QSettings 存储为 int，应原样返回
        QCOMPARE(getAITimeout(), -1);
    }

    // ────────────────────────────────────────────────────────────────
    //  默认值（从未保存过任何值）
    // ────────────────────────────────────────────────────────────────

    void testDefaultUrl()
    {
        QVERIFY(getAIApiUrl().isEmpty());
    }

    void testDefaultKey()
    {
        QVERIFY(getAIApiKey().isEmpty());
    }

    void testDefaultModel()
    {
        QVERIFY(getAIModel().isEmpty());
    }

    void testDefaultTimeout()
    {
        // timeout 字段默认值应为 30（QSettings 默认值，与 ai_helper.cpp 一致）
        QCOMPARE(getAITimeout(), 30);
    }

    // ────────────────────────────────────────────────────────────────
    //  旧版明文兼容性（未加密的 API Key 仍可读取）
    // ────────────────────────────────────────────────────────────────

    void testLegacyPlaintextKey()
    {
        // 模拟旧版未加密的存储
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        settings.setValue(QLatin1String(kKeyKey),
                          QStringLiteral("sk-legacy-plaintext-key"));
        settings.endGroup();

        const QString key = getAIApiKey();
        QCOMPARE(key, QStringLiteral("sk-legacy-plaintext-key"));
    }

    void testLegacyPlaintextEmpty()
    {
        // 旧版空值兼容
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        settings.setValue(QLatin1String(kKeyKey), QString());
        settings.endGroup();

        QVERIFY(getAIApiKey().isEmpty());
    }

    // ────────────────────────────────────────────────────────────────
    //  加密存储格式验证（通过直接操作 QSettings 来验证加解密逻辑）
    // ────────────────────────────────────────────────────────────────

    void testStoredValueHasEncryptPrefix()
    {
        // 保存后 QSettings 中的值应以 "!ENC!" 开头
        saveAIConfig(QStringLiteral("url"), QStringLiteral("my-api-key"),
                     QStringLiteral("model"), 30);

        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        const QString stored = settings.value(QLatin1String(kKeyKey)).toString();
        settings.endGroup();

        QVERIFY(stored.startsWith(QLatin1String("!ENC!")));
        // !ENC! 之后至少还有 base64 内容
        QVERIFY(stored.size() > 5);
    }

    void testBase64EncodedKeyRoundTrip()
    {
        // 模拟非 Windows 平台的 base64 编码存储，
        // 验证 decryptApiKey 能正确解码。
        // （Windows 上 DPAPI 解码会失败，然后 fallback 到 base64 解码）
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        // "hello-world-key" 的 base64: aGVsbG8td29ybGQta2V5
        settings.setValue(QLatin1String(kKeyKey),
                          QStringLiteral("!ENC!aGVsbG8td29ybGQta2V5"));
        settings.endGroup();

        QCOMPARE(getAIApiKey(), QStringLiteral("hello-world-key"));
    }

    void testBase64EncodedChineseKey()
    {
        // 中文 key 的 base64 编解码
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        // "中文密钥" 的 UTF-8 base64: 5Lit5paH5a+G6ZKl
        settings.setValue(QLatin1String(kKeyKey),
                          QStringLiteral("!ENC!5Lit5paH5a+G6ZKl"));
        settings.endGroup();

        QCOMPARE(getAIApiKey(), QStringLiteral("中文密钥"));
    }

    void testMalformedEncryptedKey()
    {
        // !ENC! 前缀但内容不是合法 base64 → 应返回空或原始内容
        QSettings settings{QLatin1String(kOrg), QLatin1String(kApp)};
        settings.beginGroup(QLatin1String(kGroup));
        settings.setValue(QLatin1String(kKeyKey),
                          QStringLiteral("!ENC!这不是base64!!!"));
        settings.endGroup();

        // 如果 base64 解码失败，QByteArray::fromBase64 返回空，
        // 最终 decryptApiKey 返回空字符串
        // 注意：也可能返回 garbage，取决于 Qt 的容错程度。
        // 这里只要求不崩溃，返回值可以是空或任意非原始内容。
        const QString key = getAIApiKey();
        // 至少不应该返回 "这不是base64"（说明没解密）
        QVERIFY(key != QStringLiteral("这不是base64!!!"));
    }

    // ────────────────────────────────────────────────────────────────
    //  getFileDiff — 空路径提前返回
    // ────────────────────────────────────────────────────────────────

    void testGetFileDiff_emptyRepoPath()
    {
        QVERIFY(getFileDiff(QString(), QStringLiteral("main.cpp")).isEmpty());
    }

    void testGetFileDiff_emptyFilePath()
    {
        QVERIFY(getFileDiff(QStringLiteral("/repo"), QString()).isEmpty());
    }

    void testGetFileDiff_bothEmpty()
    {
        QVERIFY(getFileDiff(QString(), QString()).isEmpty());
    }

    // ────────────────────────────────────────────────────────────────
    //  配置覆盖测试：保存后再次保存应覆盖旧值
    // ────────────────────────────────────────────────────────────────

    void testOverwriteConfig()
    {
        saveAIConfig(QStringLiteral("url-v1"), QStringLiteral("key-v1"),
                     QStringLiteral("model-v1"), 10);

        // 覆盖
        saveAIConfig(QStringLiteral("url-v2"), QStringLiteral("key-v2"),
                     QStringLiteral("model-v2"), 20);

        QCOMPARE(getAIApiUrl(),   QStringLiteral("url-v2"));
        QCOMPARE(getAIApiKey(),   QStringLiteral("key-v2"));
        QCOMPARE(getAIModel(),    QStringLiteral("model-v2"));
        QCOMPARE(getAITimeout(),  20);
    }

    void testPartialOverwrite()
    {
        // 只保存部分字段，其他字段应保持为空或默认
        saveAIConfig(QStringLiteral("url"), QString(), QString(), 0);

        QCOMPARE(getAIApiUrl(),   QStringLiteral("url"));
        QVERIFY(getAIApiKey().isEmpty());
        QVERIFY(getAIModel().isEmpty());
        QCOMPARE(getAITimeout(),  0);
    }
};

QTEST_MAIN(TestAiHelper)
#include "test_ai_helper.moc"
