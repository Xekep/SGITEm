#include "app/core/activate.h"

#include "app/core/activationkeystore.h"
#include "app/core/activationkeyvalidator.h"
#include "app/core/hardwarefingerprintservice.h"
#include "app/core/settings.h"

#include <QDate>

#include <utility>

namespace app::core
{
namespace
{
constexpr bool kDebugFullAccess =
#ifndef NDEBUG
    true;
#else
    false;
#endif
}

Activate::Activate()
    : keyStore_(std::make_unique<ActivationKeyStore>())
    , keyValidator_(std::make_unique<ActivationKeyValidator>())
    , hardwareFingerprintService_(std::make_unique<HardwareFingerprintService>())
{
}

Activate::~Activate() = default;

bool Activate::IsRegistered()
{
    if (kDebugFullAccess)
        return true;
    return isRegistered_;
}

bool Activate::CanActivateKey(const QString& key)
{
    QVariantMap keyInfo;
    return ValidateKey(key, keyInfo, nullptr);
}

bool Activate::ActivateKey(const QString& key, ActivationError* error)
{
    QVariantMap keyInfo;
    LegacyHardwareProfile profileToSave;
    if (!ValidateKey(key, keyInfo, &profileToSave))
    {
        if (error)
            *error = ActivationError::InvalidKey;
        return false;
    }

    // Save the profile first so a failed replacement leaves the previous key usable.
    if ((!profileToSave.platform.isEmpty() && !keyStore_->SaveLegacyProfile(key, profileToSave)) ||
        !keyStore_->SaveKey(key))
    {
        if (error)
            *error = ActivationError::StorageError;
        return false;
    }

    ApplyKeyInfo(std::move(keyInfo));
    if (error)
        *error = ActivationError::None;
    return true;
}

bool Activate::ActivateKeyFile()
{
    const QString activationKey = keyStore_->ReadKey();
    if (activationKey.isEmpty())
        return false;

    QVariantMap keyInfo;
    LegacyHardwareProfile profileToSave;
    if (!ValidateKey(activationKey, keyInfo, &profileToSave))
        return false;

    if (!profileToSave.platform.isEmpty() && !keyStore_->SaveLegacyProfile(activationKey, profileToSave))
        qWarning("Could not save the legacy activation profile");
    ApplyKeyInfo(std::move(keyInfo));
    return true;
}

bool Activate::ValidateKey(const QString& key, QVariantMap& keyInfo, LegacyHardwareProfile* profileToSave) const
{
    if (!keyValidator_->ReadSignedKey(key, keyInfo))
        return false;

    const QByteArray fingerprint = hardwareFingerprintService_->BuildFingerprint();
    if (fingerprint.isEmpty())
        return false;

    const QString hwid = keyInfo.value(QStringLiteral("hwid")).toString().trimmed();
    const auto matches = [&hwid](const QByteArray& candidate) {
        return !candidate.isEmpty() && hwid.compare(QString::fromLatin1(candidate.toHex()), Qt::CaseInsensitive) == 0;
    };
    if (matches(fingerprint))
        return true;

    // A saved profile supplies old environment values; the machine ID always comes from this system.
    const auto savedProfile = keyStore_->ReadLegacyProfile(key);
    if (savedProfile && matches(hardwareFingerprintService_->BuildLegacyFingerprint(*savedProfile)))
        return true;

    auto currentProfile = hardwareFingerprintService_->CaptureLegacyProfile();
    if (!matches(hardwareFingerprintService_->BuildLegacyFingerprint(currentProfile)))
        return false;

    if (profileToSave)
        *profileToSave = std::move(currentProfile);
    return true;
}

void Activate::ApplyKeyInfo(QVariantMap keyInfo)
{
    const auto today = QDate::currentDate();
    isExpired_ = Settings::loadActivationLatestDate() > today;
    if (!isExpired_)
        Settings::saveActivationLatestDate(today);
    keyInfo_ = std::move(keyInfo);
    isRegistered_ = true;
}

void Activate::DeleteKey()
{
    if (keyStore_ != nullptr)
        keyStore_->DeleteKey();
    isRegistered_ = false;
    isExpired_ = false;
    keyInfo_.clear();
}

QByteArray Activate::GetHWID()
{
    if (hardwareFingerprintService_ == nullptr)
        return QByteArray();
    return hardwareFingerprintService_->BuildFingerprint();
}

QString Activate::GetOrgName()
{
    if (!isRegistered_)
        return QString();
    return keyInfo_["orgname"].toString();
}

int Activate::GetOrgID()
{
    return keyInfo_["orgid"].toInt();
}

QString Activate::GetExpireDate()
{
    return keyInfo_["expiredate"].toString();
}

bool Activate::HasAccess(const QString& key)
{
    if (kDebugFullAccess)
        return true;

    if (!isRegistered_ || IsExpired())
        return false;

    return keyInfo_[key].toBool();
}

bool Activate::IsExpired()
{
    if (kDebugFullAccess)
        return false;

    const QString date = keyInfo_["expiredate"].toString();
    if (date.isEmpty())
        return false;
    if (isExpired_)
        return true;
    const QDate expireDate = QDate::fromString(date, "dd-MM-yyyy");
    return QDate::currentDate() > expireDate;
}
} // namespace app::core
