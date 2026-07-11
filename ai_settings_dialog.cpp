#include "ai_settings_dialog.h"
#include "ui_ai_settings_dialog.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QEventLoop>
#include <QUrl>
#include <QMessageBox>

#include "ai_helper.h"

AiSettingsDialog::AiSettingsDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::AiSettingsDialog)
{
    ui->setupUi(this);

    ui->editApiUrl->setText(getAIApiUrl().isEmpty()
                                ? QStringLiteral("https://api.deepseek.com/chat/completions")
                                : getAIApiUrl());
    ui->editApiKey->setText(getAIApiKey());
    ui->editModelName->setText(getAIModel().isEmpty()
                                    ? QStringLiteral("deepseek-chat")
                                    : getAIModel());
    ui->spinTimeout->setValue(getAITimeout());

    connect(ui->buttonTestConnection, &QPushButton::clicked, this, [this]() {
        QString url   = ui->editApiUrl->text().trimmed();
        QString key   = ui->editApiKey->text().trimmed();
        QString model = ui->editModelName->text().trimmed();

        if (url.isEmpty() || key.isEmpty() || model.isEmpty()) {
            QMessageBox::warning(this, "测试连接", "请先填写 API 地址、Key 和模型名称");
            return;
        }

        QJsonObject messageObj;
        messageObj["role"] = "user";
        messageObj["content"] = "请回复OK";

        QJsonArray messagesArray;
        messagesArray.append(messageObj);

        QJsonObject requestBody;
        requestBody["model"] = model;
        requestBody["messages"] = messagesArray;

        QByteArray requestData = QJsonDocument(requestBody).toJson(QJsonDocument::Compact);

        QNetworkRequest request{QUrl(url)};
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        request.setRawHeader("Authorization", ("Bearer " + key).toUtf8());
        request.setTransferTimeout(ui->spinTimeout->value() * 1000);

        QNetworkAccessManager manager;
        QNetworkReply *reply = manager.post(request, requestData);

        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        if (reply->error() != QNetworkReply::NoError) {
            QString errorDetail = reply->errorString();
            QByteArray errorBody = reply->readAll();
            if (!errorBody.isEmpty()) {
                errorDetail += "\n" + QString::fromUtf8(errorBody);
            }
            QMessageBox::warning(this, "连接失败", errorDetail);
        } else {
            QByteArray responseData = reply->readAll();
            QJsonDocument doc = QJsonDocument::fromJson(responseData);
            QString content;

            if (!doc.isNull() && doc.isObject()) {
                QJsonArray choices = doc.object()["choices"].toArray();
                if (!choices.isEmpty()) {
                    content = choices[0].toObject()["message"].toObject()["content"].toString();
                }
            }

            if (!content.isEmpty()) {
                QMessageBox::information(this, "连接成功",
                    QString("AI 返回：%1").arg(content));
            } else {
                QMessageBox::warning(this, "连接结果",
                    "请求成功但未能解析返回内容，请检查 API 地址。");
            }
        }
    });

    connect(ui->buttonSave, &QPushButton::clicked, this, [this]() {
        saveAIConfig(ui->editApiUrl->text().trimmed(),
                     ui->editApiKey->text().trimmed(),
                     ui->editModelName->text().trimmed(),
                     ui->spinTimeout->value());
        QMessageBox::information(this, "保存成功", "AI 配置已保存");
        accept();
    });

    connect(ui->buttonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

AiSettingsDialog::~AiSettingsDialog()
{
    delete ui;
}

QString AiSettingsDialog::apiUrl()   const { return ui->editApiUrl->text().trimmed(); }
QString AiSettingsDialog::apiKey()   const { return ui->editApiKey->text().trimmed(); }
QString AiSettingsDialog::modelName() const { return ui->editModelName->text().trimmed(); }
int     AiSettingsDialog::timeout()  const { return ui->spinTimeout->value(); }
