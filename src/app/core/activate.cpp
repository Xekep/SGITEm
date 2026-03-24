#include "app/core/activate.h"

#include "app/core/activationkeystore.h"
#include "app/core/activationkeyvalidator.h"
#include "app/core/hardwarefingerprintservice.h"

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
    if (keyValidator_ == nullptr || hardwareFingerprintService_ == nullptr)
        return false;

    ActivationValidationResult result;
    return keyValidator_->TryParse(key, hardwareFingerprintService_->BuildFingerprint(), &result);
}

bool Activate::ActivateKey(const QString& key)
{
    if (!ParseKey(key))
        return false;

    if (keyStore_ != nullptr)
        keyStore_->SaveKey(key);
    return isRegistered_;
}

bool Activate::ActivateKeyFile()
{
    if (keyStore_ == nullptr)
        return false;

    const QString activationKey = keyStore_->ReadKey();
    if (activationKey.isEmpty())
        return false;

    ParseKey(activationKey);
    return isRegistered_;
}

bool Activate::ParseKey(const QString& activationKey)
{
    if (keyValidator_ == nullptr || hardwareFingerprintService_ == nullptr)
        return false;

    ActivationValidationResult result;
    if (!keyValidator_->TryParse(activationKey, hardwareFingerprintService_->BuildFingerprint(), &result))
        return false;

    keyInfo_ = std::move(result.keyInfo);
    isExpired_ = result.expired;
    isRegistered_ = true;
    return true;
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
