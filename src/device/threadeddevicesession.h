#ifndef THREADEDDEVICESESSION_H
#define THREADEDDEVICESESSION_H

#include "device/devicesession.h"

namespace device
{
class DeviceBackend;

class ThreadedDeviceSession final : public IDeviceSession
{
public:
    ThreadedDeviceSession(DeviceBackend& backend, int index);
    ~ThreadedDeviceSession() override = default;

    bool OpenProtocol(bool autoReconnect = true) override;
    bool IsOpen() override;
    void CloseProtocol() override;
    void GetData() override;
    void SendData(const protocol::model::SgitemData& data) override;
    void Connect(uint8_t slaveAddr) override;
    void Disconnect() override;
    void SetGasMixSettings1(numeric::fixed gasMix, uint orgID) override;
    void SetGasMixSettings2(numeric::fixed gasMix, uint orgID) override;
    void SetGasMixSettings3(numeric::fixed gasMix, uint orgID) override;
    void SetPrimarySettings(const domain::PrimarySettings& settings) override;
    void SetTempCorr(int8_t temp) override;
    void SetTempComp(const domain::TempComp& tempComp) override;
    int GetGasType() override;
    void ResetDevice(uint8_t address) override;
    void ResetCalibration() override;
    domain::DeviceState GetState() override;
    std::unique_ptr<protocol::model::SgitemData> Result() override;
    bool IsConnected() override;
    void ResetCounters() override;
    void ResetTempCorr() override;
    void SetLegacyFallbackEnabled(bool enabled) override;
    ActiveProtocol Protocol() const override;
    QString ProtocolName() const override;
    bool IsDeprecatedProtocol() const override;
    DeviceCapabilities Capabilities() const override;
    DeviceSnapshot Snapshot() override;

private:
    DeviceBackend& backend;
    int index = 0;
};
} // namespace device

#endif // THREADEDDEVICESESSION_H


