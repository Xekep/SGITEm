#ifndef KEYGEN_H
#define KEYGEN_H
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <map>
#include "encrypt.h"



namespace app::keygen
{
class keygen
{
private:
    QString orgName;
    QString HWID;
    QString expireDate;
    std::map<int,bool> options;
    int orgID;
public:
    enum options {SN, Thresholds, LifeCounter, Valve, SensorType, DeviceClass, Calibration, SysInfo, TempThresholds, TempCompensation};

    void SetOptions(const std::map<int,bool> options);
    std::map<int,bool> GetOptions();
    QString GetKey();
    void SetOrganisationName(const QString &orgName);
    void SetHWID(const QString &HWID);
    void SetExpireDate(const QString &date);
    void SetOrganisationID(int id);
    bool ParseKey(QString key);
    QString GetOrganisationName();
    QString GetHWID();
    QString GetExpireDate();
    int GetOrganisationID();
};
} // namespace app::keygen

#endif // KEYGEN_H

