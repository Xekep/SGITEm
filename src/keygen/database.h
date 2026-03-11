#ifndef DATABASE_H
#define DATABASE_H

#include <QJsonArray>
#include <QObject>
#include <vector>

#include "requester.h"

namespace app::keygen
{
struct OrganisationInfo
{
    int ID = 0;
    QString Name;
};

struct KeyInfo
{
    int KeyID = 0;
    int OrgID = 0;
    int ReissueSourceKeyID = 0;
    QString HWID;
    QString ExpireDate;
    QString CreateDate;
    QString Comment;
    QString StatusText;
    QString RevokedAt;
    QString RevokedReason;
    QString CreatedBy;
    QString RevokedBy;
    bool Expire = false;
    bool SN = false;
    bool Thresholds = false;
    bool LifeCounter = false;
    bool SensorType = false;
    bool DeviceClass = false;
    bool Calibration = false;
    bool SysInfo = false;
    bool TempThresholds = false;
    bool TempCompensation = false;
    bool Revoked = false;
};

class Database : public QObject
{
public:
    using HandleFunc = std::function<void(const QJsonObject&)>;
    using VoidCallback = std::function<void()>;
    using ErrorCallback = std::function<void(const QString&)>;

    explicit Database(QObject* parent = nullptr);

    void setConnectionSettings(const RequesterSettings& settings);
    bool isConfigured() const;

    void AddKey(const KeyInfo& key);
    void ReissueKey(int keyID, const QString& comment);
    void RevokeKey(int keyID, const QString& reason);
    void RestoreKey(int keyID);
    void DeleteKey(int keyID);
    void DeleteOrganisation(int orgID);
    void AddOrganisation(const QString& name);
    void ReadKeys(int orgID);
    void ReadOrganisations();

    const std::vector<OrganisationInfo>& GetOrganisations() const { return organisations; }
    const std::vector<KeyInfo>& GetKeys() const { return keys; }

    VoidCallback onReadOrgsFinish;
    VoidCallback onReadKeysFinish;
    VoidCallback onOrgSuccess;
    VoidCallback onKeySuccess;
    VoidCallback onErrorConnect;
    ErrorCallback onError;

private:
    void SendRequest(const QString& apiPath,
                     const HandleFunc& onSuccess,
                     const HandleFunc& onError,
                     Requester::Type type,
                     const QVariantMap& data = QVariantMap());

    Requester requester;
    std::vector<OrganisationInfo> organisations;
    std::vector<KeyInfo> keys;
};
} // namespace app::keygen

#endif // DATABASE_H
