#ifndef APP_CORE_HARDWAREFINGERPRINTSERVICE_H
#define APP_CORE_HARDWAREFINGERPRINTSERVICE_H

#include <QByteArray>

namespace app::core
{
class HardwareFingerprintService
{
public:
    QByteArray BuildFingerprint() const;
};
} // namespace app::core

#endif // APP_CORE_HARDWAREFINGERPRINTSERVICE_H
