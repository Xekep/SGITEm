#ifndef APP_ORCHESTRATION_DEVICESESSIONMANAGER_H
#define APP_ORCHESTRATION_DEVICESESSIONMANAGER_H

#include <memory>
#include <vector>

#include <QString>

#include "device/protocolinfo.h"
#include "domain/fixed.h"
#include "domain/sgitem.h"

namespace protocol::model
{
class SgitemData;
}

namespace device
{
class DeviceBackend;
class IDeviceSession;
}

namespace app::orchestration
{
class DeviceSessionManager
{
public:
    DeviceSessionManager();
    ~DeviceSessionManager();

    void Initialize(int sessionCount);

    bool OpenPort(const QString& portName, uint baudRate = 38400);
    void ClosePort();
    void Shutdown();

    device::DeviceBackend* Backend();
    const device::DeviceBackend* Backend() const;

    std::vector<std::unique_ptr<device::IDeviceSession>>* Sessions();
    const std::vector<std::unique_ptr<device::IDeviceSession>>* Sessions() const;

    int SessionCount() const;
    device::IDeviceSession& SessionAt(int index);
    const device::IDeviceSession& SessionAt(int index) const;

    bool IsPortOpen() const;
    bool IsTransportIdle() const;
    void ResetDeviceBroadcast();
    void OpenAllProtocols(bool autoReconnect, bool legacyFallbackEnabled);
    void CloseAllProtocols();

    domain::DeviceState StateAt(int index);
    void ConnectAt(int index, int absoluteAddr);
    void RequestDataAt(int index);
    std::unique_ptr<protocol::model::SgitemData> ResultAt(int index);
    device::DeviceCapabilities CapabilitiesAt(int index);
    bool IsDeprecatedProtocolAt(int index);
    int GasTypeAt(int index);
    QString ProtocolNameAt(int index) const;

    void DisconnectAt(int index);
    void ResetDeviceAt(int index);
    void SetTempCorrAt(int index, int8_t temp);
    void SetGasMix1At(int index, numeric::fixed value, uint orgId);
    void SetGasMix2At(int index, numeric::fixed value, uint orgId);
    void SetGasMix3At(int index, numeric::fixed value, uint orgId);
    void ResetCountersAt(int index);
    void SetPrimarySettingsAt(int index, const domain::PrimarySettings& settings);
    void ResetCalibrationAt(int index);
    void DisconnectPollingSessions(int dedicatedSessionIndex);
    void DisconnectAll();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_DEVICESESSIONMANAGER_H
