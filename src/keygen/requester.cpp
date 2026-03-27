#include "requester.h"

#include <QJsonArray>
#include <QSslConfiguration>
#include <QUrl>

namespace app::keygen
{
namespace
{
bool isLocalHost(const QString& host)
{
    const QString normalized = host.trimmed().toLower();
    return normalized == QStringLiteral("localhost") ||
           normalized == QStringLiteral("127.0.0.1") ||
           normalized == QStringLiteral("::1");
}
}

const QString Requester::KeyNetworkReplyError = QStringLiteral("QNetworkReplyError");
const QString Requester::KeyContentNotFound = QStringLiteral("ContentNotFoundError");

Requester::Requester(QObject* parent)
    : QObject(parent)
    , manager_(new QNetworkAccessManager(this))
{
}

void Requester::setConnectionSettings(const RequesterSettings& value)
{
    settings_ = value;
    settings_.host = settings_.host.trimmed();
    settings_.token = settings_.token.trimmed();
}

bool Requester::isConfigured() const
{
    return !settings_.host.isEmpty() && settings_.port > 0 && !settings_.token.isEmpty();
}

void Requester::sendRequest(const QString& apiPath,
                            const HandleFunc& onSuccess,
                            const HandleFunc& onError,
                            Type type,
                            const QVariantMap& data)
{
    if (!settings_.useHttps && !isLocalHost(settings_.host))
    {
        if (onError != nullptr)
        {
            QJsonObject obj;
            obj["reason"] = QStringLiteral("Для удаленного API требуется HTTPS");
            onError(obj);
        }
        return;
    }

    QNetworkRequest request = createRequest(apiPath);
    QNetworkReply* reply = nullptr;

    switch (type) {
    case Type::Post:
        reply = manager_->post(request, variantMapToJson(data));
        break;
    case Type::Get:
        reply = manager_->get(request);
        break;
    case Type::Delete:
        reply = data.isEmpty() ? manager_->deleteResource(request)
                               : sendCustomRequest(request, QByteArrayLiteral("DELETE"), data);
        break;
    case Type::Patch:
        reply = sendCustomRequest(request, QByteArrayLiteral("PATCH"), data);
        break;
    }

    if (reply == nullptr) {
        if (onError != nullptr) {
            QJsonObject obj;
            obj["reason"] = QStringLiteral("Не удалось сформировать сетевой запрос");
            onError(obj);
        }
        return;
    }

    connect(reply, &QNetworkReply::finished, this, [onSuccess, onError, reply]() {
        QJsonObject obj = parseReply(reply);
        if (isSuccessfulReply(reply)) {
            if (onSuccess != nullptr)
                onSuccess(obj);
        } else if (onError != nullptr) {
            enrichNetworkErrors(reply, obj);
            onError(obj);
        }
        reply->close();
        reply->deleteLater();
    });
}

QByteArray Requester::variantMapToJson(const QVariantMap& data)
{
    return QJsonDocument::fromVariant(data).toJson(QJsonDocument::Compact);
}

QNetworkRequest Requester::createRequest(const QString& apiPath) const
{
    const QString scheme = settings_.useHttps ? QStringLiteral("https") : QStringLiteral("http");
    const QString url = QStringLiteral("%1://%2:%3/api/%4").arg(scheme, settings_.host).arg(settings_.port).arg(apiPath);

    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QStringLiteral("token %1").arg(settings_.token).toUtf8());
    request.setTransferTimeout(5000);

    if (settings_.useHttps)
        request.setSslConfiguration(QSslConfiguration::defaultConfiguration());

    return request;
}

QNetworkReply* Requester::sendCustomRequest(QNetworkRequest& request,
                                            const QByteArray& method,
                                            const QVariantMap& data)
{
    auto* buffer = new QBuffer;
    buffer->setData(variantMapToJson(data));
    buffer->open(QIODevice::ReadOnly);
    QNetworkReply* reply = manager_->sendCustomRequest(request, method, buffer);
    buffer->setParent(reply);
    return reply;
}

QJsonObject Requester::parseReply(QNetworkReply* reply)
{
    QJsonObject jsonObj;
    QJsonParseError parseError;
    const QByteArray replyText = reply->readAll();
    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (statusCode > 0)
        jsonObj["status"] = statusCode;

    if (replyText.trimmed().isEmpty()) {
        if (statusCode >= 400)
            jsonObj["reason"] = httpStatusText(statusCode);
        return jsonObj;
    }

    const QJsonDocument jsonDoc = QJsonDocument::fromJson(replyText, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        jsonObj["reason"] = QString::fromUtf8(replyText).trimmed();
        return jsonObj;
    }

    if (jsonDoc.isObject())
        jsonObj = jsonDoc.object();
    else if (jsonDoc.isArray())
        jsonObj["non_field_errors"] = jsonDoc.array();

    return jsonObj;
}

bool Requester::isSuccessfulReply(QNetworkReply* reply)
{
    if (reply->error() != QNetworkReply::NoError)
        return false;

    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    return code >= 200 && code < 300;
}

void Requester::enrichNetworkErrors(QNetworkReply* reply, QJsonObject& obj)
{
    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (statusCode > 0 && !obj.contains("status"))
        obj["status"] = statusCode;

    const auto replyError = reply->error();
    if (replyError == QNetworkReply::ContentNotFoundError) {
        obj[KeyContentNotFound] = reply->errorString();
        if (!obj.contains("reason"))
            obj["reason"] = httpStatusText(statusCode > 0 ? statusCode : 404);
        return;
    }

    if (replyError != QNetworkReply::NoError &&
        replyError != QNetworkReply::ContentAccessDenied &&
        replyError != QNetworkReply::ProtocolInvalidOperationError) {
        obj[KeyNetworkReplyError] = reply->errorString();
        if (!obj.contains("reason"))
            obj["reason"] = reply->errorString();
        return;
    }

    if (!obj.contains("reason"))
        obj["reason"] = httpStatusText(statusCode);
}

QString Requester::httpStatusText(int code)
{
    switch (code) {
    case 0: return QStringLiteral("Не удалось получить ответ от API");
    case 400: return QStringLiteral("Некорректный запрос");
    case 401: return QStringLiteral("Требуется авторизация");
    case 403: return QStringLiteral("Недостаточно прав");
    case 404: return QStringLiteral("Метод API не найден");
    case 405: return QStringLiteral("Метод HTTP не разрешён");
    case 409: return QStringLiteral("Конфликт данных");
    case 422: return QStringLiteral("Ошибка проверки данных");
    case 426: return QStringLiteral("API требует HTTPS");
    case 500: return QStringLiteral("Внутренняя ошибка API");
    default: return QStringLiteral("Ошибка API (%1)").arg(code);
    }
}
} // namespace app::keygen
