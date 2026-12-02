#ifndef LICENSE_H
#define LICENSE_H

#include <memory>

#include <QString>
#include <QVariantMap>

namespace app::core
{
class ActivationKeyStore;
class ActivationKeyValidator;
class HardwareFingerprintService;
struct LegacyHardwareProfile;

class Activate
{
public:
    enum class ActivationError { None, InvalidKey, StorageError };

    Activate();
    ~Activate();
    bool IsRegistered();
    bool CanActivateKey(const QString &_key);
    bool ActivateKey(const QString& key, ActivationError* error = nullptr);
    bool ActivateKeyFile();
    void DeleteKey();
    QByteArray GetHWID();
    QString GetOrgName();
    int GetOrgID();
    QString GetExpireDate();
    bool HasAccess(const QString &key);
    bool IsExpired();

private:
    bool isRegistered_ = false;
    bool isExpired_ = false;
    QVariantMap keyInfo_;
    std::unique_ptr<ActivationKeyStore> keyStore_;
    std::unique_ptr<ActivationKeyValidator> keyValidator_;
    std::unique_ptr<HardwareFingerprintService> hardwareFingerprintService_;

    Activate(const Activate&) = delete;
    Activate& operator=(const Activate&) = delete;
    bool ValidateKey(const QString& key, QVariantMap& keyInfo, LegacyHardwareProfile* profileToSave) const;
    void ApplyKeyInfo(QVariantMap keyInfo);
};
} // namespace app::core

#endif // LICENSE_H

