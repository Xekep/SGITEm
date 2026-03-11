#include "database.h"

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
}

Database::Database(QObject* parent)
    : QObject(parent)
    , requester(this)
{
}

void Database::setConnectionSettings(const RequesterSettings& settings)
{
    requester.setConnectionSettings(settings);
}

bool Database::isConfigured() const
{
    return requester.isConfigured();
}

void Database::AddKey(const KeyInfo& key)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onKeySuccess != nullptr)
                onKeySuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QJsonObject json;
    json["SN"] = key.SN;
    json["HWID"] = key.HWID;
    json["OrgID"] = key.OrgID;
    json["SysInfo"] = key.SysInfo;
    json["Thresholds"] = key.Thresholds;
    json["Expire"] = key.Expire;
    json["ExpireDate"] = key.ExpireDate;
    json["SensorType"] = key.SensorType;
    json["Calibration"] = key.Calibration;
    json["DeviceClass"] = key.DeviceClass;
    json["LifeCounter"] = key.LifeCounter;
    json["TempThresholds"] = key.TempThresholds;
    json["TempCompensation"] = key.TempCompensation;
    json["Comment"] = key.Comment;

    SendRequest("addkey", requestSuccess, nullptr, Requester::Type::Post, json.toVariantMap());
}

void Database::ReissueKey(int keyID, const QString& comment)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onKeySuccess != nullptr)
                onKeySuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("keyid", keyID);
    data.insert("comment", comment.trimmed());
    SendRequest("reissuekey", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::RevokeKey(int keyID, const QString& reason)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onKeySuccess != nullptr)
                onKeySuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("keyid", keyID);
    data.insert("reason", reason.trimmed());
    SendRequest("revokekey", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::RestoreKey(int keyID)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onKeySuccess != nullptr)
                onKeySuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("keyid", keyID);
    SendRequest("restorekey", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::DeleteKey(int keyID)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onKeySuccess != nullptr)
                onKeySuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("keyid", keyID);
    SendRequest("delkey", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::DeleteOrganisation(int orgID)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onOrgSuccess != nullptr)
                onOrgSuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("orgid", orgID);
    SendRequest("delorg", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::AddOrganisation(const QString& name)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() == 200) {
            if (onOrgSuccess != nullptr)
                onOrgSuccess();
            return;
        }
        if (onError != nullptr)
            onError(extractReason(obj));
    };

    QVariantMap data;
    data.insert("name", name.trimmed());
    SendRequest("addorg", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::ReadKeys(int orgID)
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() != 200) {
            if (onError != nullptr)
                onError(extractReason(obj));
            return;
        }

        const auto array = obj["result"].toArray();
        keys.clear();
        keys.reserve(array.size());
        for (const QJsonValue& item : array) {
            KeyInfo key;
            key.KeyID = item["KeyID"].toInt();
            key.OrgID = item["OrgID"].toInt();
            key.ReissueSourceKeyID = item["ReissueSourceKeyID"].toInt();
            key.HWID = item["HWID"].toString();
            key.Expire = item["Expire"].toBool();
            key.ExpireDate = item["ExpireDate"].toString();
            key.SN = item["SN"].toBool();
            key.Thresholds = item["Thresholds"].toBool();
            key.LifeCounter = item["LifeCounter"].toBool();
            key.SensorType = item["SensorType"].toBool();
            key.DeviceClass = item["DeviceClass"].toBool();
            key.Calibration = item["Calibration"].toBool();
            key.SysInfo = item["SysInfo"].toBool();
            key.TempThresholds = item["TempThresholds"].toBool();
            key.TempCompensation = item["TempCompensation"].toBool();
            key.CreateDate = item["CreateDate"].toString();
            key.Comment = item["Comment"].toString();
            key.StatusText = item["StatusText"].toString();
            key.Revoked = item["Revoked"].toBool();
            key.RevokedAt = item["RevokedAt"].toString();
            key.RevokedReason = item["RevokedReason"].toString();
            key.CreatedBy = item["CreatedBy"].toString();
            key.RevokedBy = item["RevokedBy"].toString();
            keys.push_back(key);
        }
        if (onReadKeysFinish != nullptr)
            onReadKeysFinish();
    };

    QVariantMap data;
    data.insert("orgid", orgID);
    SendRequest("keyslist", requestSuccess, nullptr, Requester::Type::Post, data);
}

void Database::ReadOrganisations()
{
    const HandleFunc requestSuccess = [this](const QJsonObject& obj) {
        if (obj["status"].toInt() != 200) {
            if (onError != nullptr)
                onError(extractReason(obj));
            return;
        }

        const auto array = obj["result"].toArray();
        organisations.clear();
        organisations.reserve(array.size());
        for (const QJsonValue& item : array)
            organisations.push_back({item["ID"].toInt(), item["Name"].toString()});

        if (onReadOrgsFinish != nullptr)
            onReadOrgsFinish();
    };

    SendRequest("orgslist", requestSuccess, nullptr, Requester::Type::Get);
}

void Database::SendRequest(const QString& apiPath,
                           const HandleFunc& requestSuccess,
                           const HandleFunc& requestError,
                           Requester::Type type,
                           const QVariantMap& data)
{
    if (!requester.isConfigured()) {
        if (requestError != nullptr) {
            QJsonObject obj;
            obj["reason"] = QStringLiteral("Не заданы параметры подключения к API");
            requestError(obj);
        } else if (onError != nullptr) {
            onError(QStringLiteral("Не заданы параметры подключения к API"));
        }
        return;
    }

    const HandleFunc fallbackError = [this, requestError](const QJsonObject& obj) {
        if (requestError != nullptr) {
            requestError(obj);
            return;
        }

        if (obj[Requester::KeyNetworkReplyError].isString()) {
            if (onErrorConnect != nullptr)
                onErrorConnect();
            return;
        }

        if (obj["reason"].isString()) {
            if (onError != nullptr)
                onError(obj["reason"].toString());
            return;
        }

        if (onErrorConnect != nullptr)
            onErrorConnect();
    };

    requester.sendRequest(apiPath, requestSuccess, fallbackError, type, data);
}
} // namespace app::keygen

