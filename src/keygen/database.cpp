#include "database.h"

#include <QJsonArray>

namespace app::keygen
{
namespace
{
QString extractReason(const QJsonObject& obj)
{
    if (obj["reason"].isString())
        return obj["reason"].toString();
    if (obj["error"].isObject())
        return obj["error"].toObject().value("message").toString();
    return QStringLiteral("Не удалось обработать ответ API");
}

bool isOkStatus(const QJsonObject& obj)
{
    const int status = obj["status"].toInt();
    return status >= 200 && status < 300;
}

QString missingConnectionSettingsText()
{
    return QStringLiteral("Не заданы параметры подключения к API");
}

QVariantMap makeIdPayload(const char* key, int value)
{
    QVariantMap data;
    data.insert(QLatin1String(key), value);
    return data;
}

KeyInfo parseKeyInfo(const QJsonValue& item)
{
    KeyInfo key;
    key.KeyID = item["KeyID"].toInt();
    key.OrgID = item["OrgID"].toInt();
    key.ReissueSourceKeyID = item["ReissueSourceKeyID"].toInt();
    key.HWID = item["HWID"].toString();
    key.Expire = item["Expire"].toBool();
    key.ExpireDate = item["ExpireDate"].toString();
    key.CapabilitiesMask = static_cast<KeyCapabilitiesMask>(item["CapabilitiesMask"].toInt());
    key.CreateDate = item["CreateDate"].toString();
    key.Comment = item["Comment"].toString();
    key.StatusText = item["StatusText"].toString();
    key.Revoked = item["Revoked"].toBool();
    key.RevokedAt = item["RevokedAt"].toString();
    key.RevokedReason = item["RevokedReason"].toString();
    key.CreatedBy = item["CreatedBy"].toString();
    key.RevokedBy = item["RevokedBy"].toString();
    return key;
}

OrganisationInfo parseOrganisationInfo(const QJsonValue& item)
{
    return {item["ID"].toInt(), item["Name"].toString()};
}

ParsedKeyDetails parseCheckedKeyDetails(const QJsonObject& payload)
{
    ParsedKeyDetails details;
    details.organisationName = payload.value("organisationName").toString();
    details.organisationId = payload.value("organisationId").toInt();
    details.hwid = payload.value("hwid").toString();
    details.expireDate = payload.value("expireDate").toString();
    details.capabilitiesMask = static_cast<KeyCapabilitiesMask>(payload.value("capabilitiesMask").toInt());
    details.generatedUtc = payload.value("generatedUtc").toVariant().toLongLong();
    return details;
}
} // namespace

Database::Database(QObject* parent)
    : QObject(parent)
    , requester_(this)
{
}

void Database::setConnectionSettings(const RequesterSettings& settings)
{
    requester_.setConnectionSettings(settings);
}

bool Database::isConfigured() const
{
    return requester_.isConfigured();
}

void Database::addKey(const KeyInfo& key)
{
    QJsonObject json;
    json["HWID"] = key.HWID;
    json["OrgID"] = key.OrgID;
    json["Expire"] = key.Expire;
    json["ExpireDate"] = key.ExpireDate;
    json["CapabilitiesMask"] = static_cast<int>(key.CapabilitiesMask);
    json["Comment"] = key.Comment;

    sendMutationRequest(QStringLiteral("addkey"), json.toVariantMap(), onKeySuccess);
}

void Database::reissueKey(int keyID, const QString& comment)
{
    QVariantMap data = makeIdPayload("keyid", keyID);
    data.insert(QStringLiteral("comment"), comment.trimmed());
    sendMutationRequest(QStringLiteral("reissuekey"), data, onKeySuccess);
}

void Database::revokeKey(int keyID, const QString& reason)
{
    QVariantMap data = makeIdPayload("keyid", keyID);
    data.insert(QStringLiteral("reason"), reason.trimmed());
    sendMutationRequest(QStringLiteral("revokekey"), data, onKeySuccess);
}

void Database::restoreKey(int keyID)
{
    sendMutationRequest(QStringLiteral("restorekey"), makeIdPayload("keyid", keyID), onKeySuccess);
}

void Database::deleteKey(int keyID)
{
    sendMutationRequest(QStringLiteral("delkey"), makeIdPayload("keyid", keyID), onKeySuccess);
}

void Database::deleteOrganisation(int orgID)
{
    sendMutationRequest(QStringLiteral("delorg"), makeIdPayload("orgid", orgID), onOrgSuccess);
}

void Database::addOrganisation(const QString& name)
{
    QVariantMap data;
    data.insert(QStringLiteral("name"), name.trimmed());
    sendMutationRequest(QStringLiteral("addorg"), data, onOrgSuccess);
}

void Database::readKeys(int orgID)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (!isOkStatus(obj))
        {
            if (onError != nullptr)
                onError(extractReason(obj));
            return;
        }

        const auto array = obj["result"].toArray();
        keys_.clear();
        keys_.reserve(array.size());
        for (const QJsonValue& item : array)
            keys_.push_back(parseKeyInfo(item));

        if (onReadKeysFinished != nullptr)
            onReadKeysFinished();
    };

    sendRequest(
        QStringLiteral("keyslist"),
        requestSuccess,
        nullptr,
        Requester::Type::Post,
        makeIdPayload("orgid", orgID));
}

void Database::readOrganisations()
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (!isOkStatus(obj))
        {
            if (onError != nullptr)
                onError(extractReason(obj));
            return;
        }

        const auto array = obj["result"].toArray();
        organisations_.clear();
        organisations_.reserve(array.size());
        for (const QJsonValue& item : array)
            organisations_.push_back(parseOrganisationInfo(item));

        if (onReadOrganisationsFinished != nullptr)
            onReadOrganisationsFinished();
    };

    sendRequest(QStringLiteral("orgslist"), requestSuccess, nullptr, Requester::Type::Get);
}

void Database::buildKey(const KeyBuildRequest& request,
                        const BuildKeyCallback& onSuccess,
                        const ErrorCallback& onError)
{
    QVariantMap data;
    data.insert(QStringLiteral("orgname"), request.organisationName.trimmed());
    data.insert(QStringLiteral("orgid"), request.organisationId);
    data.insert(QStringLiteral("hwid"), request.hwid.trimmed());
    data.insert(QStringLiteral("expiredate"), request.expireDate.trimmed());
    data.insert(QStringLiteral("caps"), static_cast<int>(request.capabilitiesMask));

    sendRequest(
        QStringLiteral("buildkey"),
        [onSuccess, onError](const QJsonObject& obj) {
            if (!isOkStatus(obj))
            {
                if (onError != nullptr)
                    onError(extractReason(obj));
                return;
            }

            const QString encodedKey = obj.value("result").toObject().value("key").toString();
            if (encodedKey.isEmpty())
            {
                if (onError != nullptr)
                    onError(QStringLiteral("API вернул пустой ключ"));
                return;
            }

            if (onSuccess != nullptr)
                onSuccess(encodedKey);
        },
        [onError](const QJsonObject& obj) {
            if (onError != nullptr)
                onError(extractReason(obj));
        },
        Requester::Type::Post,
        data);
}

void Database::checkKey(const QString& encodedKey,
                        const CheckKeyCallback& onSuccess,
                        const ErrorCallback& onError)
{
    QVariantMap data;
    data.insert(QStringLiteral("key"), encodedKey.trimmed());

    sendRequest(
        QStringLiteral("checkkey"),
        [onSuccess, onError](const QJsonObject& obj) {
            if (!isOkStatus(obj))
            {
                if (onError != nullptr)
                    onError(extractReason(obj));
                return;
            }

            if (onSuccess != nullptr)
                onSuccess(parseCheckedKeyDetails(obj.value("result").toObject()));
        },
        [onError](const QJsonObject& obj) {
            if (onError != nullptr)
                onError(extractReason(obj));
        },
        Requester::Type::Post,
        data);
}

Database::HandleFunc Database::makeMutationHandler(const VoidCallback& onSuccess)
{
    return [this, onSuccess](const QJsonObject& obj) {
        if (isOkStatus(obj))
        {
            if (onSuccess != nullptr)
                onSuccess();
            return;
        }

        if (onError != nullptr)
            onError(extractReason(obj));
    };
}

void Database::sendMutationRequest(const QString& apiPath,
                                   const QVariantMap& data,
                                   const VoidCallback& onSuccess)
{
    sendRequest(apiPath, makeMutationHandler(onSuccess), nullptr, Requester::Type::Post, data);
}

void Database::sendRequest(const QString& apiPath,
                           const HandleFunc& requestSuccess,
                           const HandleFunc& requestError,
                           Requester::Type type,
                           const QVariantMap& data)
{
    if (!requester_.isConfigured())
    {
        if (requestError != nullptr)
        {
            QJsonObject obj;
            obj["reason"] = missingConnectionSettingsText();
            requestError(obj);
        }
        else if (onError != nullptr)
        {
            onError(missingConnectionSettingsText());
        }
        return;
    }

    const HandleFunc fallbackError = [this, requestError](const QJsonObject& obj) {
        if (requestError != nullptr)
        {
            requestError(obj);
            return;
        }

        if (obj[Requester::KeyNetworkReplyError].isString())
        {
            if (onErrorConnect != nullptr)
                onErrorConnect();
            return;
        }

        if (obj["reason"].isString())
        {
            if (onError != nullptr)
                onError(obj["reason"].toString());
            return;
        }

        if (onErrorConnect != nullptr)
            onErrorConnect();
    };

    requester_.sendRequest(apiPath, requestSuccess, fallbackError, type, data);
}
} // namespace app::keygen
