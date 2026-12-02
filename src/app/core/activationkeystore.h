#ifndef APP_CORE_ACTIVATIONKEYSTORE_H
#define APP_CORE_ACTIVATIONKEYSTORE_H

#include <optional>

#include "app/core/hardwarefingerprintservice.h"

namespace app::core
{
class ActivationKeyStore
{
public:
    ActivationKeyStore();

    QString ReadKey() const;
    bool SaveKey(const QString& key) const;
    bool DeleteKey() const;
    QString KeyFilePath() const;
    std::optional<LegacyHardwareProfile> ReadLegacyProfile(const QString& key) const;
    bool SaveLegacyProfile(const QString& key, const LegacyHardwareProfile& profile) const;

private:
    QString fileName_;
};
} // namespace app::core

#endif // APP_CORE_ACTIVATIONKEYSTORE_H
