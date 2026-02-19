#include "device/devicesession.h"

namespace device
{
DeviceSession::DeviceSession()
    : impl(std::make_unique<protocol::SgitemProtocol>())
{
}

bool DeviceSession::OpenProtocol(Port* port, bool autoReconnect)
{
    return impl->OpenProtocol(port, autoReconnect);
}

bool DeviceSession::IsOpen()
{
    return impl->IsOpen();
}

void DeviceSession::CloseProtocol()
{
    impl->CloseProtocol();
}

void DeviceSession::GetData()
{
    impl->GetData();
}

void DeviceSession::SendData(const domain::SgitemData& data)
{
    impl->SendData(data);
}

void DeviceSession::Connect(uint8_t slaveAddr)
{
    impl->Connect(slaveAddr);
}

void DeviceSession::Disconnect()
{
    impl->Disconnect();
}

void DeviceSession::SetGasMixSettings1(numeric::fixed gasMix, uint orgID)
{
    impl->SetGasMixSettings1(gasMix, orgID);
}

void DeviceSession::SetGasMixSettings2(numeric::fixed gasMix, uint orgID)
{
    impl->SetGasMixSettings2(gasMix, orgID);
}

void DeviceSession::SetGasMixSettings3(numeric::fixed gasMix, uint orgID)
{
    impl->SetGasMixSettings3(gasMix, orgID);
}

void DeviceSession::SetPrimarySettings(const domain::PrimarySettings& settings)
{
    impl->SetPrimarySettings(settings);
}

void DeviceSession::SetTempCorr(int8_t temp)
{
    impl->SetTempCorr(temp);
}

void DeviceSession::SetTempComp(const domain::TempComp& tempComp)
{
    impl->SetTempComp(tempComp);
}

int DeviceSession::GetGasType()
{
    return impl->GetGasType();
}

void DeviceSession::ResetDevice()
{
    impl->ResetDevice();
}

void DeviceSession::ResetCalibration()
{
    impl->ResetCalibration();
}

domain::DeviceState DeviceSession::GetState()
{
    return impl->GetState();
}

std::unique_ptr<domain::SgitemData> DeviceSession::Result()
{
    return impl->Result();
}

bool DeviceSession::IsConnected()
{
    return impl->IsConnected();
}

void DeviceSession::ResetCounters()
{
    impl->ResetCounters();
}

void DeviceSession::ResetTempCorr()
{
    impl->ResetTempCorr();
}

void DeviceSession::SetLegacyFallbackEnabled(bool enabled)
{
    impl->SetLegacyFallbackEnabled(enabled);
}

ActiveProtocol DeviceSession::Protocol() const
{
    if (impl->GetState().Connected)
        return impl->IsModern() ? ActiveProtocol::Modern : ActiveProtocol::Legacy;
    return ActiveProtocol::Unknown;
}

QString DeviceSession::ProtocolName() const
{
    return impl->ProtocolName();
}

bool DeviceSession::IsDeprecatedProtocol() const
{
    return impl->IsDeprecatedProtocol();
}

DeviceCapabilities DeviceSession::Capabilities() const
{
    DeviceCapabilities caps;
    const auto protocol = Protocol();
    if (protocol == ActiveProtocol::Modern)
    {
        caps.supportsTempCompWrite = true;
        caps.supportsExtendedSystemInfo = true;
        caps.supportsTempThresholds = true;
    }
    return caps;
}

DeviceSnapshot DeviceSession::Snapshot()
{
    DeviceSnapshot snapshot;
    snapshot.state = GetState();
    auto data = Result();
    if (data != nullptr)
        snapshot.data = std::make_shared<domain::SgitemData>(*data);
    snapshot.protocol = Protocol();
    snapshot.protocolName = ProtocolName();
    snapshot.isDeprecatedProtocol = IsDeprecatedProtocol();
    snapshot.capabilities = Capabilities();
    return snapshot;
}

void DeviceSession::ResetDeviceBroadcast(Port& port)
{
    protocol::SgitemProtocol::ResetDeviceBroadcast(port);
}
} // namespace device


