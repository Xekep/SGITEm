#include "app/orchestration/devicesessionmanager.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "device/devicebackend.h"
#include "device/threadeddevicesession.h"

namespace app::orchestration
{
struct DeviceSessionManager::Impl
{
    std::unique_ptr<device::DeviceBackend> backend;
    std::vector<std::unique_ptr<device::IDeviceSession>> sessions;
};

DeviceSessionManager::DeviceSessionManager() : impl_(std::make_unique<Impl>())
{
}

DeviceSessionManager::~DeviceSessionManager() = default;

void DeviceSessionManager::Initialize(int sessionCount)
{
    impl_->backend = std::make_unique<device::DeviceBackend>();
    impl_->sessions.clear();
    impl_->sessions.reserve(std::max(0, sessionCount));
    for (int i = 0; i < sessionCount; ++i)
        impl_->sessions.push_back(std::make_unique<device::ThreadedDeviceSession>(*impl_->backend, i));
}

bool DeviceSessionManager::OpenPort(const QString& portName, uint baudRate)
{
    return impl_->backend != nullptr && impl_->backend->OpenPort(portName, baudRate);
}

void DeviceSessionManager::ClosePort()
{
    if (impl_->backend != nullptr)
        impl_->backend->ClosePort();
}

void DeviceSessionManager::Shutdown()
{
    if (impl_->backend != nullptr)
        impl_->backend->Shutdown();
}

int DeviceSessionManager::SessionCount() const
{
    return static_cast<int>(impl_->sessions.size());
}

device::IDeviceSession& DeviceSessionManager::SessionAt(int index)
{
    return *impl_->sessions.at(index);
}

const device::IDeviceSession& DeviceSessionManager::SessionAt(int index) const
{
    return *impl_->sessions.at(index);
}

bool DeviceSessionManager::IsPortOpen() const
{
    return impl_->backend != nullptr && impl_->backend->IsPortOpen();
}

bool DeviceSessionManager::IsTransportIdle() const
{
    return impl_->backend != nullptr && impl_->backend->IsTransportIdle();
}

bool DeviceSessionManager::StartDiscovery(std::function<void(std::optional<QVector<int>>)> completed)
{
    return impl_->backend && impl_->backend->StartDiscovery(std::move(completed));
}

void DeviceSessionManager::CancelDiscovery()
{
    if (impl_->backend)
        impl_->backend->CancelDiscovery();
}

bool DeviceSessionManager::IsDiscoveryActive() const
{
    return impl_->backend && impl_->backend->IsDiscoveryActive();
}

void DeviceSessionManager::PrepareExclusiveAccess(int index)
{
    if (impl_->backend != nullptr)
        impl_->backend->PrepareExclusiveAccess(index);
}

void DeviceSessionManager::ResetDeviceBroadcast()
{
    if (impl_->backend != nullptr)
        impl_->backend->ResetDeviceBroadcast();
}

void DeviceSessionManager::OpenAllProtocols(bool autoReconnect, bool legacyFallbackEnabled)
{
    for (auto& session : impl_->sessions)
    {
        session->OpenProtocol(autoReconnect);
        session->SetLegacyFallbackEnabled(legacyFallbackEnabled);
    }
}

void DeviceSessionManager::CloseAllProtocols()
{
    for (auto& session : impl_->sessions)
        session->CloseProtocol();
}

domain::DeviceState DeviceSessionManager::StateAt(int index)
{
    return SessionAt(index).GetState();
}

void DeviceSessionManager::ConnectAt(int index, int absoluteAddr)
{
    SessionAt(index).Connect(static_cast<uint8_t>(absoluteAddr));
}

void DeviceSessionManager::RequestDataAt(int index)
{
    SessionAt(index).GetData();
}

std::unique_ptr<protocol::model::SgitemData> DeviceSessionManager::ResultAt(int index)
{
    return SessionAt(index).Result();
}

device::DeviceSnapshot DeviceSessionManager::SnapshotAt(int index)
{
    return SessionAt(index).Snapshot();
}

device::DeviceCapabilities DeviceSessionManager::CapabilitiesAt(int index)
{
    return SessionAt(index).Capabilities();
}

bool DeviceSessionManager::IsDeprecatedProtocolAt(int index)
{
    return SessionAt(index).IsDeprecatedProtocol();
}

device::WriteScope DeviceSessionManager::TempCorrWriteScopeAt(int index) const
{
    switch (SessionAt(index).Protocol())
    {
    case device::ActiveProtocol::Legacy:
        return device::WriteScope::BroadcastPerBus;
    case device::ActiveProtocol::Modern:
    case device::ActiveProtocol::Unknown:
    default:
        return device::WriteScope::AddressedPerDevice;
    }
}

int DeviceSessionManager::GasTypeAt(int index)
{
    return SessionAt(index).GetGasType();
}

QString DeviceSessionManager::ProtocolNameAt(int index) const
{
    return SessionAt(index).ProtocolName();
}

void DeviceSessionManager::DisconnectAt(int index)
{
    SessionAt(index).Disconnect();
}

void DeviceSessionManager::ResetDeviceAt(int index, uint8_t address)
{
    SessionAt(index).ResetDevice(address);
}

void DeviceSessionManager::SetTempCorrAt(int index, int8_t temp)
{
    SessionAt(index).SetTempCorr(temp);
}

void DeviceSessionManager::SetGasMix1At(int index, numeric::fixed value, uint orgId)
{
    SessionAt(index).SetGasMixSettings1(value, orgId);
}

void DeviceSessionManager::SetGasMix2At(int index, numeric::fixed value, uint orgId)
{
    SessionAt(index).SetGasMixSettings2(value, orgId);
}

void DeviceSessionManager::SetGasMix3At(int index, numeric::fixed value, uint orgId)
{
    SessionAt(index).SetGasMixSettings3(value, orgId);
}

void DeviceSessionManager::ResetCountersAt(int index)
{
    SessionAt(index).ResetCounters();
}

void DeviceSessionManager::SetPrimarySettingsAt(int index, const domain::PrimarySettings& settings)
{
    SessionAt(index).SetPrimarySettings(settings);
}

void DeviceSessionManager::ResetCalibrationAt(int index)
{
    SessionAt(index).ResetCalibration();
}

void DeviceSessionManager::DisconnectPollingSessions(int dedicatedSessionIndex)
{
    const int sessionCount = std::min(dedicatedSessionIndex, SessionCount());
    for (int i = 0; i < sessionCount; ++i)
        impl_->sessions.at(i)->Disconnect();
}

void DeviceSessionManager::DisconnectAll()
{
    for (auto& session : impl_->sessions)
        session->Disconnect();
}
} // namespace app::orchestration
