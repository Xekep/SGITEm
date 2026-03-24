#include "app/core/hardwarefingerprintservice.h"

#include <QCryptographicHash>
#include <QNetworkInterface>
#include <QSysInfo>

#include <algorithm>

namespace app::core
{
QByteArray HardwareFingerprintService::BuildFingerprint() const
{
    QStringList hwParts;
    hwParts << "SGITEm";
    hwParts << QSysInfo::kernelType();
    hwParts << QSysInfo::kernelVersion();
    hwParts << QSysInfo::productType();
    hwParts << QSysInfo::productVersion();
    hwParts << QSysInfo::currentCpuArchitecture();

    const QByteArray machineId = QSysInfo::machineUniqueId();
    if (!machineId.isEmpty())
        hwParts << QString::fromLatin1(machineId.toHex());

    QList<QString> macAddresses;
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
    const int maxMacs = std::min(2, static_cast<int>(macAddresses.size()));
    for (int i = 0; i < maxMacs; ++i)
        hwParts << macAddresses.at(i);

    return QCryptographicHash::hash(hwParts.join("|").toUtf8(), QCryptographicHash::Sha1);
}
} // namespace app::core
