#include "database.h"

namespace app::keygen
{
void Database::AddKey(KeyInfo key)
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            emit KeySuccess();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });

    QJsonObject json;
    json["SN"] = key.SN;
    json["HWID"] = key.HWID;
    json["OrgID"] = key.OrgID;
    json["Valve"] = key.Valve;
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

    SendRequest("addkey", f, nullptr, Requester::Type::POST, json.toVariantMap());
}

void Database::DeleteKey(int keyID)
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            emit KeySuccess();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });
    QVariantMap data;
    data.insert("keyid", keyID);
    SendRequest("delkey", f, nullptr, Requester::Type::POST, data);
}

void Database::DeleteOrganisation(int orgID)
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            emit OrgSuccess();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });
    QVariantMap data;
    data.insert("orgid", orgID);
    SendRequest("delorg", f, nullptr, Requester::Type::POST, data);
}

void Database::AddOrganisation(const QString& name)
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            emit OrgSuccess();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });
    QVariantMap data;
    data.insert("name", name);
    SendRequest("addorg", f, nullptr, Requester::Type::POST, data);
}

void Database::ReadKeys(int orgID)
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            auto array = obj["result"].toArray();
            keys.clear();
            for(QJsonValue item : array)
            {
                KeyInfo key;
                key.KeyID = item["KeyID"].toInt();
                key.OrgID = item["OrgID"].toInt();
                key.HWID = item["HWID"].toString();
                key.Expire = item["Expire"].toInt();
                key.ExpireDate = item["ExpireDate"].toString();
                key.SN = item["SN"].toInt();
                key.Thresholds = item["Thresholds"].toInt();
                key.LifeCounter = item["LifeCounter"].toInt();
                key.Valve = item["Valve"].toInt();
                key.SensorType = item["SensorType"].toInt();
                key.DeviceClass = item["DeviceClass"].toInt();
                key.Calibration = item["Calibration"].toInt();
                key.SysInfo = item["SysInfo"].toInt();
                key.TempThresholds = item["TempThresholds"].toInt();
                key.TempCompensation = item["TempCompensation"].toInt();
                key.CreateDate = item["CreateDate"].toString();
                key.Comment = item["Comment"].toString();
                keys.push_back(key);
            }
            emit ReadKeysFinish();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });
    QVariantMap data;
    data.insert("orgid", orgID);
    SendRequest("keyslist", f, nullptr, Requester::Type::POST, data);
}

void Database::ReadOrganisations()
{
    handleFunc f ([this](const QJsonObject & obj)
    {
        if (obj["status"].toInt() == 200)
        {
            auto array = obj["result"].toArray();
            organisdations.clear();
            for(QJsonValue item : array)
            {
                int id = item["ID"].toInt();
                QString name = item["Name"].toString();
                organisdations.push_back({id, name});
            }
            emit ReadOrgsFinish();
        }
        else
        {
            if(obj["reason"].isUndefined())
                emit ErrorConnect();
            else
                emit Error(obj["reason"].toString());
        }
        return;
    });    

    SendRequest("orgslist", f, nullptr, Requester::Type::GET);
}

void Database::SendRequest(const QString& apiStr, const handleFunc& funcSuccess,
                           const handleFunc& funcErr, Requester::Type type, const QVariantMap& data)
{
    auto* r = new Requester(this);
    //QSslConfiguration sslConfiguration(QSslConfiguration::defaultConfiguration());
    //sslConfiguration.setProtocol(QSsl::TlsV1_0);
    bool portOk = false;
    const int envPort = qEnvironmentVariableIntValue("SGITEM_KEYGEN_API_PORT", &portOk);
    const int apiPort = portOk ? envPort : 8080;
    const QString apiHost = qEnvironmentVariable("SGITEM_KEYGEN_API_HOST", "192.168.0.89");
    r->initRequester(apiHost, apiPort, nullptr);

    r->setToken(token);
    const handleFunc successWrapper = [funcSuccess, r](const QJsonObject& obj) {
        if (funcSuccess != nullptr)
            funcSuccess(obj);
        r->deleteLater();
    };
    const handleFunc errorWrapper = [funcErr, r](const QJsonObject& obj) {
        if (funcErr != nullptr)
            funcErr(obj);
        r->deleteLater();
    };
    r->sendRequest(apiStr, successWrapper, errorWrapper, type, data);
}
} // namespace app::keygen

