#ifndef DEVICESNAPSHOT_H
#define DEVICESNAPSHOT_H

#include <memory>
#include <QtGlobal>
#include <QString>

#include "domain/sgitem.h"
#include "device/protocolinfo.h"
#include "protocol/model/sgitempayload.h"

namespace device
{
struct DeviceSnapshot
{
    domain::DeviceState state{};
    std::shared_ptr<const protocol::model::SgitemData> data{};
    ActiveProtocol protocol = ActiveProtocol::Unknown;
    QString protocolName = "UNKNOWN";
    bool isDeprecatedProtocol = false;
    DeviceCapabilities capabilities{};
    qint64 lastSuccessfulReadMonotonicMs = 0;
    qint64 threshold2OrOverloadStartedMonotonicMs = 0;
    bool threshold2OrOverloadActive = false;
};
} // namespace device

#endif // DEVICESNAPSHOT_H
