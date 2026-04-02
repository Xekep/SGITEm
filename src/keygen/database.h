#ifndef DATABASE_H
#define DATABASE_H

#include <QObject>
#include <vector>

#include "keycapabilities.h"
#include "keygendtos.h"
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
    KeyCapabilitiesMask CapabilitiesMask = 0;
    bool Revoked = false;
};

class Database : public QObject
{
public:
    using HandleFunc = std::function<void(const QJsonObject&)>;
    using VoidCallback = std::function<void()>;
    using ErrorCallback = std::function<void(const QString&)>;
    using BuildKeyCallback = std::function<void(const QString&)>;
    using CheckKeyCallback = std::function<void(const ParsedKeyDetails&)>;

    explicit Database(QObject* parent = nullptr);

    void setConnectionSettings(const RequesterSettings& settings);
    bool isConfigured() const;

    void addKey(const KeyInfo& key);
    void reissueKey(int keyID, const QString& comment);
    void revokeKey(int keyID, const QString& reason);
    void restoreKey(int keyID);
    void deleteKey(int keyID);
    void deleteOrganisation(int orgID);
    void addOrganisation(const QString& name);
    void readKeys(int orgID);
    void readOrganisations();
    void buildKey(const KeyBuildRequest& request, const BuildKeyCallback& onSuccess, const ErrorCallback& onError);
    void checkKey(const QString& encodedKey, const CheckKeyCallback& onSuccess, const ErrorCallback& onError);

    const std::vector<OrganisationInfo>& organisations() const { return organisations_; }
    const std::vector<KeyInfo>& keys() const { return keys_; }

    VoidCallback onReadOrganisationsFinished;
    VoidCallback onReadKeysFinished;
    VoidCallback onOrgSuccess;
    VoidCallback onKeySuccess;
    VoidCallback onErrorConnect;
    ErrorCallback onError;

private:
    HandleFunc makeMutationHandler(const VoidCallback& onSuccess);
    void sendMutationRequest(const QString& apiPath,
                             const QVariantMap& data,
                             const VoidCallback& onSuccess);
    void sendRequest(const QString& apiPath,
                     const HandleFunc& onSuccess,
                     const HandleFunc& onError,
                     Requester::Type type,
                     const QVariantMap& data = QVariantMap());

    Requester requester_;
    std::vector<OrganisationInfo> organisations_;
    std::vector<KeyInfo> keys_;
};
} // namespace app::keygen

#endif // DATABASE_H
