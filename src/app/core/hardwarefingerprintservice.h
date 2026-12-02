#ifndef APP_CORE_HARDWAREFINGERPRINTSERVICE_H
#define APP_CORE_HARDWAREFINGERPRINTSERVICE_H

#include <QByteArray>
#include <QStringList>

namespace app::core
{
struct LegacyHardwareProfile
{
    QStringList platform;
    QStringList adapters;
};

class HardwareFingerprintService
{
public:
    QByteArray BuildFingerprint() const;
    LegacyHardwareProfile CaptureLegacyProfile() const;
    QByteArray BuildLegacyFingerprint(const LegacyHardwareProfile& profile) const;
};
} // namespace app::core

#endif // APP_CORE_HARDWAREFINGERPRINTSERVICE_H
