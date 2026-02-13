#include "device/devicebackend.h"

#include <optional>
#include <type_traits>
#include <utility>
#include <QMetaObject>
#include <QObject>
#include <QThread>
#include "device/serialport.h"

namespace device
{
namespace
{
constexpr int kSessionCount = 7;

class DeviceBackendWorker final : public QObject
{
public:
    void EnsureInitialized()
    {
        if (!serial)
            serial = std::make_unique<SerialPort>();

        if (sessions.empty())
        {
            sessions.reserve(kSessionCount);
            for (int i = 0; i < kSessionCount; ++i)
                sessions.push_back(std::make_unique<DeviceSession>());
        }
    }

    bool OpenPort(const QString& portName, uint baudRate)
    {
        EnsureInitialized();
        if (serial->IsOpen())
            return true;
        return serial->Open(portName, baudRate);
    }

    bool IsPortOpen()
    {
        EnsureInitialized();
        return serial->IsOpen();
    }

    void ClosePort()
    {
        if (!serial)
            return;
        if (serial->IsOpen())
            serial->Close();
    }

    bool OpenProtocol(int index, bool autoReconnect)
    {
        EnsureInitialized();
        auto* session = SessionAt(index);
        if (!session || !serial || !serial->IsOpen())
            return false;
        return session->OpenProtocol(serial.get(), autoReconnect);
    }

    bool IsProtocolOpen(int index)
    {
        auto* session = SessionAt(index);
        return session ? session->IsOpen() : false;
    }

    void CloseProtocol(int index)
    {
        if (auto* session = SessionAt(index))
            session->CloseProtocol();
    }

    void GetData(int index)
    {
        if (auto* session = SessionAt(index))
            session->GetData();
    }

    void SendData(int index, const domain::SgitemData& data)
    {
        if (auto* session = SessionAt(index))
            session->SendData(data);
    }

    void ConnectDevice(int index, uint8_t slaveAddr)
    {
        if (auto* session = SessionAt(index))
            session->Connect(slaveAddr);
    }

    void DisconnectDevice(int index)
    {
        if (auto* session = SessionAt(index))
            session->Disconnect();
    }

    void SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
    {
        if (auto* session = SessionAt(index))
            session->SetGasMixSettings1(gasMix, orgID);
    }

    void SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
    {
        if (auto* session = SessionAt(index))
            session->SetGasMixSettings2(gasMix, orgID);
    }

    void SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
    {
        if (auto* session = SessionAt(index))
            session->SetGasMixSettings3(gasMix, orgID);
    }

    void SetPrimarySettings(int index, const domain::PrimarySettings& settings)
    {
        if (auto* session = SessionAt(index))
            session->SetPrimarySettings(settings);
    }

    void SetTempCorr(int index, int8_t temp)
    {
        if (auto* session = SessionAt(index))
            session->SetTempCorr(temp);
    }

    void SetTempComp(int index, const domain::TempComp& tempComp)
    {
        if (auto* session = SessionAt(index))
            session->SetTempComp(tempComp);
    }

    int GetGasType(int index)
    {
        if (auto* session = SessionAt(index))
            return session->GetGasType();
        return 0;
    }

    void ResetDevice(int index)
    {
        if (auto* session = SessionAt(index))
            session->ResetDevice();
    }

    void ResetCalibration(int index)
    {
        if (auto* session = SessionAt(index))
            session->ResetCalibration();
    }

    domain::DeviceState GetState(int index)
    {
        if (auto* session = SessionAt(index))
            return session->GetState();
        return domain::DeviceState{};
    }

    std::unique_ptr<domain::SgitemData> Result(int index)
    {
        if (auto* session = SessionAt(index))
            return session->Result();
        return nullptr;
    }

    bool IsConnected(int index)
    {
        if (auto* session = SessionAt(index))
            return session->IsConnected();
        return false;
    }

    void ResetCounters(int index)
    {
        if (auto* session = SessionAt(index))
            session->ResetCounters();
    }

    void ResetTempCorr(int index)
    {
        if (auto* session = SessionAt(index))
            session->ResetTempCorr();
    }

    void SetLegacyFallbackEnabled(int index, bool enabled)
    {
        if (auto* session = SessionAt(index))
            session->SetLegacyFallbackEnabled(enabled);
    }

    ActiveProtocol Protocol(int index)
    {
        if (auto* session = SessionAt(index))
            return session->Protocol();
        return ActiveProtocol::Unknown;
    }

    DeviceCapabilities Capabilities(int index)
    {
        if (auto* session = SessionAt(index))
            return session->Capabilities();
        return DeviceCapabilities{};
    }

    void ResetDeviceBroadcast()
    {
        if (serial && serial->IsOpen())
            DeviceSession::ResetDeviceBroadcast(*serial);
    }

    void Shutdown()
    {
        for (auto& session : sessions)
            session->CloseProtocol();
        sessions.clear();

        if (serial)
        {
            if (serial->IsOpen())
                serial->Close();
            serial.reset();
        }
    }

private:
    DeviceSession* SessionAt(int index)
    {
        EnsureInitialized();
        if (index < 0 || index >= static_cast<int>(sessions.size()))
            return nullptr;
        return sessions[static_cast<size_t>(index)].get();
    }

    std::unique_ptr<SerialPort> serial;
    std::vector<std::unique_ptr<DeviceSession>> sessions;
};

DeviceBackendWorker* Impl(QObject* worker)
{
    return static_cast<DeviceBackendWorker*>(worker);
}
}

DeviceBackend::DeviceBackend(QObject* parent)
    : QObject(parent)
{
    worker = new DeviceBackendWorker();
    worker->moveToThread(&workerThread);
    connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread.start();
}

DeviceBackend::~DeviceBackend()
{
    Invoke([this]() { Impl(worker)->Shutdown(); });
    workerThread.quit();
    workerThread.wait();
}

template <typename F>
auto DeviceBackend::Invoke(F&& fn) -> decltype(fn())
{
    using ReturnType = decltype(fn());

    if (QThread::currentThread() == worker->thread())
        return fn();

    if constexpr (std::is_void_v<ReturnType>)
    {
        QMetaObject::invokeMethod(worker, [call = std::forward<F>(fn)]() mutable {
            call();
        }, Qt::BlockingQueuedConnection);
    }
    else
    {
        std::optional<ReturnType> result;
        QMetaObject::invokeMethod(worker, [call = std::forward<F>(fn), &result]() mutable {
            result = call();
        }, Qt::BlockingQueuedConnection);
        return std::move(*result);
    }
}

bool DeviceBackend::OpenPort(const QString& portName, uint baudRate)
{
    return Invoke([this, &portName, baudRate]() { return Impl(worker)->OpenPort(portName, baudRate); });
}

bool DeviceBackend::IsPortOpen()
{
    return Invoke([this]() { return Impl(worker)->IsPortOpen(); });
}

void DeviceBackend::ClosePort()
{
    Invoke([this]() { Impl(worker)->ClosePort(); });
}

bool DeviceBackend::OpenProtocol(int index, bool autoReconnect)
{
    return Invoke([this, index, autoReconnect]() { return Impl(worker)->OpenProtocol(index, autoReconnect); });
}

bool DeviceBackend::IsProtocolOpen(int index)
{
    return Invoke([this, index]() { return Impl(worker)->IsProtocolOpen(index); });
}

void DeviceBackend::CloseProtocol(int index)
{
    Invoke([this, index]() { Impl(worker)->CloseProtocol(index); });
}

void DeviceBackend::GetData(int index)
{
    Invoke([this, index]() { Impl(worker)->GetData(index); });
}

void DeviceBackend::SendData(int index, const domain::SgitemData& data)
{
    Invoke([this, index, &data]() { Impl(worker)->SendData(index, data); });
}

void DeviceBackend::ConnectDevice(int index, uint8_t slaveAddr)
{
    Invoke([this, index, slaveAddr]() { Impl(worker)->ConnectDevice(index, slaveAddr); });
}

void DeviceBackend::DisconnectDevice(int index)
{
    Invoke([this, index]() { Impl(worker)->DisconnectDevice(index); });
}

void DeviceBackend::SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
{
    Invoke([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings1(index, gasMix, orgID); });
}

void DeviceBackend::SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
{
    Invoke([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings2(index, gasMix, orgID); });
}

void DeviceBackend::SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
{
    Invoke([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings3(index, gasMix, orgID); });
}

void DeviceBackend::SetPrimarySettings(int index, const domain::PrimarySettings& settings)
{
    Invoke([this, index, &settings]() { Impl(worker)->SetPrimarySettings(index, settings); });
}

void DeviceBackend::SetTempCorr(int index, int8_t temp)
{
    Invoke([this, index, temp]() { Impl(worker)->SetTempCorr(index, temp); });
}

void DeviceBackend::SetTempComp(int index, const domain::TempComp& tempComp)
{
    Invoke([this, index, &tempComp]() { Impl(worker)->SetTempComp(index, tempComp); });
}

int DeviceBackend::GetGasType(int index)
{
    return Invoke([this, index]() { return Impl(worker)->GetGasType(index); });
}

void DeviceBackend::ResetDevice(int index)
{
    Invoke([this, index]() { Impl(worker)->ResetDevice(index); });
}

void DeviceBackend::ResetCalibration(int index)
{
    Invoke([this, index]() { Impl(worker)->ResetCalibration(index); });
}

domain::DeviceState DeviceBackend::GetState(int index)
{
    return Invoke([this, index]() { return Impl(worker)->GetState(index); });
}

std::unique_ptr<domain::SgitemData> DeviceBackend::Result(int index)
{
    return Invoke([this, index]() { return Impl(worker)->Result(index); });
}

bool DeviceBackend::IsConnected(int index)
{
    return Invoke([this, index]() { return Impl(worker)->IsConnected(index); });
}

void DeviceBackend::ResetCounters(int index)
{
    Invoke([this, index]() { Impl(worker)->ResetCounters(index); });
}

void DeviceBackend::ResetTempCorr(int index)
{
    Invoke([this, index]() { Impl(worker)->ResetTempCorr(index); });
}

void DeviceBackend::SetLegacyFallbackEnabled(int index, bool enabled)
{
    Invoke([this, index, enabled]() { Impl(worker)->SetLegacyFallbackEnabled(index, enabled); });
}

ActiveProtocol DeviceBackend::Protocol(int index)
{
    return Invoke([this, index]() { return Impl(worker)->Protocol(index); });
}

DeviceCapabilities DeviceBackend::Capabilities(int index)
{
    return Invoke([this, index]() { return Impl(worker)->Capabilities(index); });
}

void DeviceBackend::ResetDeviceBroadcast()
{
    Invoke([this]() { Impl(worker)->ResetDeviceBroadcast(); });
}
} // namespace device


