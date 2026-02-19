#ifndef DEVICESESSION_H
#define DEVICESESSION_H

#include <memory>
#include <QString>
#include "domain/sgitem.h"
#include "protocol/sgitemprotocol.h"

namespace device
{
enum class ActiveProtocol
{
    Unknown,
    Modern,
    Legacy
};

struct DeviceCapabilities
{
    bool supportsTempCompWrite = false;
    bool supportsExtendedSystemInfo = false;
    bool supportsTempThresholds = false;
};

struct DeviceSnapshot
{
    domain::DeviceState state{};
    std::shared_ptr<const domain::SgitemData> data{};
    ActiveProtocol protocol = ActiveProtocol::Unknown;
    QString protocolName = "UNKNOWN";
    bool isDeprecatedProtocol = false;
    DeviceCapabilities capabilities{};
};

class IDeviceSession
{
public:
    virtual ~IDeviceSession() = default;
    virtual bool OpenProtocol(Port* port, bool autoReconnect = true) = 0;
    virtual bool IsOpen() = 0;
    virtual void CloseProtocol() = 0;
    virtual void GetData() = 0;
    virtual void SendData(const domain::SgitemData& data) = 0;
    virtual void Connect(uint8_t slaveAddr) = 0;
    virtual void Disconnect() = 0;
    virtual void SetGasMixSettings1(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings2(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings3(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetPrimarySettings(const domain::PrimarySettings& settings) = 0;
    virtual void SetTempCorr(int8_t temp) = 0;
    virtual void SetTempComp(const domain::TempComp& tempComp) = 0;
    virtual int GetGasType() = 0;
    virtual void ResetDevice() = 0;
    virtual void ResetCalibration() = 0;
    virtual domain::DeviceState GetState() = 0;
    virtual std::unique_ptr<domain::SgitemData> Result() = 0;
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

class DeviceSession final : public IDeviceSession
{
public:
    DeviceSession();
    ~DeviceSession() override = default;

    bool OpenProtocol(Port* port, bool autoReconnect = true) override;
    bool IsOpen() override;
    void CloseProtocol() override;
    void GetData() override;
    void SendData(const domain::SgitemData& data) override;
    void Connect(uint8_t slaveAddr) override;
    void Disconnect() override;
    void SetGasMixSettings1(numeric::fixed gasMix, uint orgID) override;
    void SetGasMixSettings2(numeric::fixed gasMix, uint orgID) override;
    void SetGasMixSettings3(numeric::fixed gasMix, uint orgID) override;
    void SetPrimarySettings(const domain::PrimarySettings& settings) override;
    void SetTempCorr(int8_t temp) override;
    void SetTempComp(const domain::TempComp& tempComp) override;
    int GetGasType() override;
    void ResetDevice() override;
    void ResetCalibration() override;
    domain::DeviceState GetState() override;
    std::unique_ptr<domain::SgitemData> Result() override;
    bool IsConnected() override;
    void ResetCounters() override;
    void ResetTempCorr() override;
    void SetLegacyFallbackEnabled(bool enabled) override;
    ActiveProtocol Protocol() const override;
    QString ProtocolName() const override;
    bool IsDeprecatedProtocol() const override;
    DeviceCapabilities Capabilities() const override;
    DeviceSnapshot Snapshot() override;
    static void ResetDeviceBroadcast(Port& port);

private:
    std::unique_ptr<protocol::SgitemProtocol> impl;
};
} // namespace device

#endif // DEVICESESSION_H


