#ifndef DATABASE_H
#define DATABASE_H

#include <QObject>
#include <QJsonArray>
#include <vector>
#include "requester.h"

namespace app::keygen
{
struct OrganisationInfo
{
    int ID;
    QString Name;
};

struct KeyInfo
{
    int KeyID;
    int OrgID;
    QString HWID;
    QString ExpireDate;
    QString CreateDate;
    QString Comment;
    bool Expire;
    bool SN;
    bool Thresholds;
    bool LifeCounter;
    bool Valve;
    bool SensorType;
    bool DeviceClass;
    bool Calibration;
    bool SysInfo;
    bool TempThresholds;
    bool TempCompensation;
};

class Database : public QObject
{
    Q_OBJECT
public:
    typedef std::function<void(const QJsonObject &)> handleFunc;

    Database(const QString& token) : token(token) {  };
    void AddKey(KeyInfo key);
    void DeleteKey(int keyID);
    void DeleteOrganisation(int orgID);
    void AddOrganisation(const QString& name);
    void ReadKeys(int orgID);
    void ReadOrganisations();

    std::vector<OrganisationInfo> GetOrganisations() { return organisdations; };
    std::vector<KeyInfo> GetKeys() { return keys; };
private:
    QString token;
    std::vector<OrganisationInfo> organisdations;
    std::vector<KeyInfo> keys;

    void SendRequest(const QString& apiStr, const handleFunc& funcSuccess,
                     const handleFunc& funcErr, Requester::Type type, const QVariantMap& data = QVariantMap());

signals:
    void ReadOrgsFinish();
    void ReadKeysFinish();
    void OrgSuccess();
    void KeySuccess();
    void ErrorConnect();
    void Error(QString reason);
};
} // namespace app::keygen

#endif // DATABASE_H

