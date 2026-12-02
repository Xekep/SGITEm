#ifndef DEVICESESSION_H
#define DEVICESESSION_H

#include "domain/sgitem.h"
#include "device/devicesnapshot.h"
#include "protocol/model/sgitempayload.h"

namespace device
{
class IDeviceSession
{
public:
    virtual ~IDeviceSession() = default;
    virtual bool OpenProtocol(bool autoReconnect = true) = 0;
    virtual bool IsOpen() = 0;
    virtual void CloseProtocol() = 0;
    virtual void GetData() = 0;
    virtual void SendData(const protocol::model::SgitemData& data) = 0;
    virtual void Connect(uint8_t slaveAddr) = 0;
    virtual void Disconnect() = 0;
    virtual void SetGasMixSettings1(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings2(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings3(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetPrimarySettings(const domain::PrimarySettings& settings) = 0;
    virtual void SetTempCorr(int8_t temp) = 0;
    virtual void SetTempComp(const domain::TempComp& tempComp) = 0;
    virtual int GetGasType() = 0;
    virtual void ResetDevice(uint8_t address) = 0;
    virtual void ResetCalibration() = 0;
    virtual domain::DeviceState GetState() = 0;
    virtual std::unique_ptr<protocol::model::SgitemData> Result() = 0;
    virtual bool IsConnected() = 0;
    virtual void ResetCounters() = 0;
    virtual void ResetTempCorr() = 0;
    virtual void SetLegacyFallbackEnabled(bool enabled) = 0;
    virtual ActiveProtocol Protocol() const = 0;
    virtual QString ProtocolName() const = 0;
    virtual bool IsDeprecatedProtocol() const = 0;
    virtual DeviceCapabilities Capabilities() const = 0;
    virtual DeviceSnapshot Snapshot() = 0;
};
} // namespace device

#endif // DEVICESESSION_H


