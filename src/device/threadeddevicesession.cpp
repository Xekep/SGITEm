#include "device/threadeddevicesession.h"
#include "device/devicebackend.h"

namespace device
{
ThreadedDeviceSession::ThreadedDeviceSession(DeviceBackend& backend, int index)
    : backend(backend), index(index)
{
}

bool ThreadedDeviceSession::OpenProtocol(bool autoReconnect)
{
    return backend.OpenProtocol(index, autoReconnect);
}

bool ThreadedDeviceSession::IsOpen()
{
    return backend.IsProtocolOpen(index);
}

void ThreadedDeviceSession::CloseProtocol()
{
    backend.CloseProtocol(index);
}

void ThreadedDeviceSession::GetData()
{
    backend.GetData(index);
}

void ThreadedDeviceSession::SendData(const protocol::model::SgitemData& data)
{
    backend.SendData(index, data);
}

void ThreadedDeviceSession::Connect(uint8_t slaveAddr)
{
    backend.ConnectDevice(index, slaveAddr);
}

void ThreadedDeviceSession::Disconnect()
{
    backend.DisconnectDevice(index);
}

void ThreadedDeviceSession::SetGasMixSettings1(numeric::fixed gasMix, uint orgID)
{
    backend.SetGasMixSettings1(index, gasMix, orgID);
}

void ThreadedDeviceSession::SetGasMixSettings2(numeric::fixed gasMix, uint orgID)
{
    backend.SetGasMixSettings2(index, gasMix, orgID);
}

void ThreadedDeviceSession::SetGasMixSettings3(numeric::fixed gasMix, uint orgID)
{
    backend.SetGasMixSettings3(index, gasMix, orgID);
}

void ThreadedDeviceSession::SetPrimarySettings(const domain::PrimarySettings& settings)
{
    backend.SetPrimarySettings(index, settings);
}

void ThreadedDeviceSession::SetTempCorr(int8_t temp)
{
    backend.SetTempCorr(index, temp);
}

void ThreadedDeviceSession::SetTempComp(const domain::TempComp& tempComp)
{
    backend.SetTempComp(index, tempComp);
}

int ThreadedDeviceSession::GetGasType()
{
    return backend.GetGasType(index);
}

void ThreadedDeviceSession::ResetDevice(uint8_t address)
{
    backend.ResetDevice(index, address);
}

void ThreadedDeviceSession::ResetCalibration()
{
    backend.ResetCalibration(index);
}

domain::DeviceState ThreadedDeviceSession::GetState()
{
    return backend.GetState(index);
}

std::unique_ptr<protocol::model::SgitemData> ThreadedDeviceSession::Result()
{
    return backend.Result(index);
}

bool ThreadedDeviceSession::IsConnected()
{
    return backend.IsConnected(index);
}

void ThreadedDeviceSession::ResetCounters()
{
    backend.ResetCounters(index);
}

void ThreadedDeviceSession::ResetTempCorr()
{
    backend.ResetTempCorr(index);
}

void ThreadedDeviceSession::SetLegacyFallbackEnabled(bool enabled)
{
    backend.SetLegacyFallbackEnabled(index, enabled);
}

ActiveProtocol ThreadedDeviceSession::Protocol() const
{
    return backend.Protocol(index);
}

QString ThreadedDeviceSession::ProtocolName() const
{
    return backend.ProtocolName(index);
}

bool ThreadedDeviceSession::IsDeprecatedProtocol() const
{
    return backend.IsDeprecatedProtocol(index);
}

DeviceCapabilities ThreadedDeviceSession::Capabilities() const
{
    return backend.Capabilities(index);
}

DeviceSnapshot ThreadedDeviceSession::Snapshot()
{
    return backend.Snapshot(index);
}
} // namespace device


