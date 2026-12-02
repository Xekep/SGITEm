#include "app/core/hardwarefingerprintservice.h"

#include <QCryptographicHash>
#include <QNetworkInterface>
#include <QSysInfo>

#include <algorithm>

namespace app::core
{
QByteArray HardwareFingerprintService::BuildFingerprint() const
{
    const QByteArray machineId = QSysInfo::machineUniqueId();
    if (machineId.isEmpty())
        return {};

    // Keep the existing 40-character HWID format used by the key generator.
    return QCryptographicHash::hash("SGITEm:machine-id:v2:" + machineId,
                                    QCryptographicHash::Sha256).left(20);
}

LegacyHardwareProfile HardwareFingerprintService::CaptureLegacyProfile() const
{
    const QStringList platform{QSysInfo::kernelType(), QSysInfo::kernelVersion(), QSysInfo::productType(),
                               QSysInfo::productVersion(), QSysInfo::currentCpuArchitecture()};
    QStringList macAddresses;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces())
    {
        if (iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;

        const QString mac = iface.hardwareAddress().trimmed().toUpper();
        if (mac.isEmpty() || mac == "00:00:00:00:00:00")
            continue;

        macAddresses.push_back(mac);
    }

    std::sort(macAddresses.begin(), macAddresses.end());
    return {platform, macAddresses.mid(0, 2)};
}

QByteArray HardwareFingerprintService::BuildLegacyFingerprint(const LegacyHardwareProfile& profile) const
{
    const QByteArray machineId = QSysInfo::machineUniqueId();
    const auto validPart = [](const QString& part) { return !part.contains(u'|'); };
    if (machineId.isEmpty() || profile.platform.size() != 5 || profile.adapters.size() > 2 ||
        !std::all_of(profile.platform.cbegin(), profile.platform.cend(), validPart) ||
        !std::all_of(profile.adapters.cbegin(), profile.adapters.cend(), validPart))
        return {};

    QStringList hwParts{QStringLiteral("SGITEm")};
    hwParts.append(profile.platform);
    hwParts.append(QString::fromLatin1(machineId.toHex()));
    hwParts.append(profile.adapters);

    return QCryptographicHash::hash(hwParts.join("|").toUtf8(), QCryptographicHash::Sha1);
}
} // namespace app::core
