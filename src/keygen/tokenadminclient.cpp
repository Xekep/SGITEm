#include "tokenadminclient.h"

#include <QJsonArray>
#include <QJsonObject>

namespace app::keygen
{
namespace
{
ApiTokenInfo parseTokenInfo(const QJsonObject& obj)
{
    ApiTokenInfo info;
    info.id = obj.value("ID").toInt();
    info.label = obj.value("Label").toString();
    info.scopes = obj.value("Scopes").toString();
    info.comment = obj.value("Comment").toString();
    info.createdAt = obj.value("CreatedAt").toString();
    info.lastUsedAt = obj.value("LastUsedAt").toString();
    info.createdBy = obj.value("CreatedBy").toString();
    info.active = obj.value("Active").toBool();
    return info;
}
} // namespace

TokenAdminClient::TokenAdminClient(const RequesterSettings& settings, QObject* parent)
    : QObject(parent)
    , requester_(this)
{
    requester_.setConnectionSettings(settings);
}

void TokenAdminClient::readTokens(const TokensCallback& onSuccess, const ErrorCallback& onError)
{
    requester_.sendRequest(
        QStringLiteral("tokenslist"),
        [onSuccess](const QJsonObject& obj) {
            TokenListResult result;
            const QJsonObject payload = obj.value("result").toObject();
            result.currentActorId = payload.value("currentActorId").toInt();

            const QJsonArray tokens = payload.value("tokens").toArray();
            result.tokens.reserve(tokens.size());
            for (const QJsonValue& item : tokens)
                result.tokens.push_back(parseTokenInfo(item.toObject()));

            if (onSuccess != nullptr)
                onSuccess(result);
        },
        [onError](const QJsonObject& obj) {
            if (onError != nullptr)
                onError(extractError(obj));
        },
        Requester::Type::Get);
}

void TokenAdminClient::createToken(const QString& label,
                                   const QStringList& scopes,
                                   const QString& comment,
                                   const CreateCallback& onSuccess,
                                   const ErrorCallback& onError)
{
    QVariantList scopeValues;
    for (const QString& scope : scopes)
        scopeValues.push_back(scope);

    QVariantMap data;
    data.insert(QStringLiteral("label"), label.trimmed());
    data.insert(QStringLiteral("scopes"), scopeValues);
    data.insert(QStringLiteral("comment"), comment.trimmed());

    requester_.sendRequest(
        QStringLiteral("addtoken"),
        [onSuccess](const QJsonObject& obj) {
            const QJsonObject payload = obj.value("result").toObject();

            CreatedTokenInfo result;
            result.id = payload.value("ID").toInt();
            result.label = payload.value("Label").toString();
            result.scopes = payload.value("Scopes").toString();
            result.plainToken = payload.value("Token").toString();

            if (onSuccess != nullptr)
                onSuccess(result);
        },
        [onError](const QJsonObject& obj) {
            if (onError != nullptr)
                onError(extractError(obj));
        },
        Requester::Type::Post,
        data);
}

void TokenAdminClient::setTokenActive(int tokenId,
                                      bool active,
                                      const SuccessCallback& onSuccess,
                                      const ErrorCallback& onError)
{
    QVariantMap data;
    data.insert(QStringLiteral("tokenid"), tokenId);
    data.insert(QStringLiteral("active"), active);

    requester_.sendRequest(
        QStringLiteral("settokenactive"),
        [onSuccess](const QJsonObject&) {
            if (onSuccess != nullptr)
                onSuccess();
        },
        [onError](const QJsonObject& obj) {
            if (onError != nullptr)
                onError(extractError(obj));
        },
        Requester::Type::Post,
        data);
}

QString TokenAdminClient::extractError(const QJsonObject& obj)
{
    const QString reason = obj.value("reason").toString();
    if (!reason.isEmpty())
        return reason;

    return QStringLiteral("Не удалось выполнить операцию с токенами");
}
} // namespace app::keygen
