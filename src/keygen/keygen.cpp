#include "keygen.h"

namespace app::keygen
{
void keygen::SetOrganisationID(int id)
{
    this->orgID = id;
}

void keygen::SetOrganisationName(const QString &orgName)
{
    this->orgName = orgName;
}

void keygen::SetHWID(const QString &HWID)
{
    this->HWID = HWID;
}

void keygen::SetExpireDate(const QString &date)
{
    expireDate = date;
}

std::map<int,bool> keygen::GetOptions()
{
    return options;
}

void keygen::SetOptions(const std::map<int,bool> options)
{
    this->options = options;
}

QString keygen::GetKey()
{
    QJsonObject json;
    json["sn"] = options[SN];
    json["Thresholds"] = options[Thresholds];
    json["lifecounter"] = options[LifeCounter];
    json["sensortype"] = options[SensorType];
    json["deviceclass"] = options[DeviceClass];
    json["calibration"] = options[Calibration];
    json["sysinfo"] = options[SysInfo];
    json["tThresholds"] = options[TempThresholds];
    json["tcomp"] = options[TempCompensation];
    json["hwid"] = HWID;
    json["orgname"] = orgName;
    json["expiredate"] = expireDate;
    json["orgid"] = orgID;
    QString text = QJsonDocument(json).toJson(QJsonDocument::Indented);
    return encrypt::encryptData(text);
}

bool keygen::ParseKey(QString key)
{
    QString buff = encrypt::decryptData(key);

    QJsonDocument doc = QJsonDocument::fromJson(buff.toUtf8());
    if(doc.isNull())
        return false;

    QJsonObject json = doc.object();

    options.clear();

    options.insert({ SN, json["sn"].toBool() });
    options.insert({ Thresholds, json["Thresholds"].toBool() });
    options.insert({ LifeCounter, json["lifecounter"].toBool() });
    options.insert({ SensorType, json["sensortype"].toBool() });
    options.insert({ DeviceClass, json["deviceclass"].toBool() });
    options.insert({ Calibration, json["calibration"].toBool() });
    options.insert({ SysInfo, json["sysinfo"].toBool() });
    options.insert({ TempThresholds, json["tThresholds"].toBool() });
    options.insert({ TempCompensation, json["tcomp"].toBool() });
    orgName = json["orgname"].toString();
    HWID = json["hwid"].toString();
    expireDate = json["expiredate"].toString();
    orgID = json["orgid"].toInt();
    return true;

}

int keygen::GetOrganisationID()
{
    return orgID;
}

QString keygen::GetOrganisationName()
{
    return orgName;
}

QString keygen::GetHWID()
{
    return HWID;
}

QString keygen::GetExpireDate()
{
    return expireDate;
}
} // namespace app::keygen


