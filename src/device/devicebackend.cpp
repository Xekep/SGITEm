#include "device/devicebackend.h"

#include <optional>
#include <type_traits>
#include <utility>
#include <QMetaObject>
#include <QObject>
#include <QDebug>
#include <QThread>
#include <QTimer>
#include "device/serialport.h"

namespace device
{
namespace
{
constexpr int kWriteBarrierReleaseIdleChecks = 3;
constexpr int kWriteBarrierDrainStepMs = 20;
constexpr int kWriteBarrierQuietWindowMs = 120;
constexpr int kWriteBarrierDrainMaxMs = 1200;
constexpr int kBroadcastResetRepeats = 3;
constexpr int kBroadcastResetGapMs = 40;
constexpr int kBroadcastWriteFlushMs = 120;

class DeviceBackendWorker final : public QObject
{
public:
    void EnsureInitialized(int minSessionCount = 1)
    {
        if (!serial)
            serial = std::make_unique<SerialPort>();

        if (minSessionCount < 1)
            minSessionCount = 1;

        if (static_cast<int>(sessions.size()) < minSessionCount)
        {
            sessions.reserve(static_cast<size_t>(minSessionCount));
            while (static_cast<int>(sessions.size()) < minSessionCount)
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
        UpdateWriteBarrier();
        EnsureInitialized();
        auto* session = SessionAt(index);
        if (!session || !serial || !serial->IsOpen())
            return false;
        return session->OpenProtocol(serial.get(), autoReconnect);
    }

    bool IsProtocolOpen(int index)
    {
        UpdateWriteBarrier();
        auto* session = SessionAt(index);
        return session ? session->IsOpen() : false;
    }

    void CloseProtocol(int index)
    {
        UpdateWriteBarrier();
        if (auto* session = SessionAt(index))
            session->CloseProtocol();
    }

    void GetData(int index)
    {
        InvokeSessionRead(index, true, [](DeviceSession& session) { session.GetData(); });
    }

    void SendData(int index, const domain::SgitemData& data)
    {
        InvokeSessionWrite(index, [&data](DeviceSession& session) { session.SendData(data); });
    }

    void ConnectDevice(int index, uint8_t slaveAddr)
    {
        InvokeSessionRead(index, true, [slaveAddr](DeviceSession& session) { session.Connect(slaveAddr); });
    }

    void DisconnectDevice(int index)
    {
        InvokeSessionRead(index, false, [](DeviceSession& session) { session.Disconnect(); });
    }

    void SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](DeviceSession& session) {
            session.SetGasMixSettings1(gasMix, orgID);
        });
    }

    void SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](DeviceSession& session) {
            session.SetGasMixSettings2(gasMix, orgID);
        });
    }

    void SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](DeviceSession& session) {
            session.SetGasMixSettings3(gasMix, orgID);
        });
    }

    void SetPrimarySettings(int index, const domain::PrimarySettings& settings)
    {
        InvokeSessionWrite(index, [&settings](DeviceSession& session) { session.SetPrimarySettings(settings); });
    }

    void SetTempCorr(int index, int8_t temp)
    {
        InvokeSessionWrite(index, [temp](DeviceSession& session) { session.SetTempCorr(temp); });
    }

    void SetTempComp(int index, const domain::TempComp& tempComp)
    {
        InvokeSessionWrite(index, [&tempComp](DeviceSession& session) { session.SetTempComp(tempComp); });
    }

    int GetGasType(int index)
    {
        return QuerySession(index, 0, [](DeviceSession& session) { return session.GetGasType(); });
    }

    void ResetDevice(int index)
    {
        InvokeSessionWrite(index, [](DeviceSession& session) { session.ResetDevice(); });
    }

    void ResetCalibration(int index)
    {
        InvokeSessionWrite(index, [](DeviceSession& session) { session.ResetCalibration(); });
    }

    domain::DeviceState GetState(int index)
    {
        return QuerySession(index,
                            domain::DeviceState{},
                            [](DeviceSession& session) { return session.GetState(); });
    }

    std::unique_ptr<domain::SgitemData> Result(int index)
    {
        return QuerySession(index,
                            std::unique_ptr<domain::SgitemData>{},
                            [](DeviceSession& session) { return session.Result(); });
    }

    bool IsConnected(int index)
    {
        return QuerySession(index, false, [](DeviceSession& session) { return session.IsConnected(); });
    }

    void ResetCounters(int index)
    {
        InvokeSessionWrite(index, [](DeviceSession& session) { session.ResetCounters(); });
    }

    void ResetTempCorr(int index)
    {
        InvokeSessionWrite(index, [](DeviceSession& session) { session.ResetTempCorr(); });
    }

    void SetLegacyFallbackEnabled(int index, bool enabled)
    {
        InvokeSessionRead(index, false, [enabled](DeviceSession& session) {
            session.SetLegacyFallbackEnabled(enabled);
        });
    }

    ActiveProtocol Protocol(int index)
    {
        return QuerySession(index,
                            ActiveProtocol::Unknown,
                            [](DeviceSession& session) { return session.Protocol(); });
    }

    QString ProtocolName(int index)
    {
        return QuerySession(index, QString("UNKNOWN"), [](DeviceSession& session) {
            return session.ProtocolName();
        });
    }

    bool IsDeprecatedProtocol(int index)
    {
        return QuerySession(index, false, [](DeviceSession& session) {
            return session.IsDeprecatedProtocol();
        });
    }

    DeviceCapabilities Capabilities(int index)
    {
        return QuerySession(index,
                            DeviceCapabilities{},
                            [](DeviceSession& session) { return session.Capabilities(); });
    }

    bool IsAnySessionBusy(int sessionCount)
    {
        UpdateWriteBarrier();
        if (writeBarrierActive)
            return true;

        EnsureInitialized(sessionCount);
        const int count = std::min(sessionCount, static_cast<int>(sessions.size()));
        for (int i = 0; i < count; ++i)
        {
            if (sessions[static_cast<size_t>(i)] != nullptr &&
                sessions[static_cast<size_t>(i)]->GetState().Busy)
                return true;
        }
        return false;
    }

    void ResetDeviceBroadcast()
    {
        UpdateWriteBarrier();
        EnsureInitialized();

        for (auto& session : sessions)
        {
            if (session != nullptr)
                session->Disconnect();
        }
        DrainTransportQuietWindow();

        if (serial && serial->IsOpen())
        {
            for (int i = 0; i < kBroadcastResetRepeats; ++i)
            {
                DeviceSession::ResetDeviceBroadcast(*serial);
                serial->WaitForBytesWritten(kBroadcastWriteFlushMs);
                if (i + 1 < kBroadcastResetRepeats)
                    QThread::msleep(kBroadcastResetGapMs);
            }
        }
    }

    void Shutdown()
    {
        writeBarrierActive = false;
        writeBarrierOwner = -1;
        writeBarrierIdleChecks = 0;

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
    template <typename F>
    void InvokeSessionRead(int index, bool obeyWriteBarrier, F&& fn)
    {
        UpdateWriteBarrier();
        if (obeyWriteBarrier && IsWriteBarrierBlocking(index))
            return;
        if (auto* session = SessionAt(index))
            fn(*session);
    }

    template <typename F>
    void InvokeSessionWrite(int index, F&& fn)
    {
        UpdateWriteBarrier();
        BeginWriteBarrier(index);
        if (auto* session = SessionAt(index))
            fn(*session);
    }

    template <typename T, typename F>
    T QuerySession(int index, T fallback, F&& fn)
    {
        UpdateWriteBarrier();
        if (auto* session = SessionAt(index))
            return fn(*session);
        return fallback;
    }

    void DrainTransportQuietWindow()
    {
        if (serial == nullptr || !serial->IsOpen())
            return;

        int quietElapsed = 0;
        int totalElapsed = 0;
        while (totalElapsed < kWriteBarrierDrainMaxMs)
        {
            const QByteArray pending = serial->ReadAll();
            if (pending.isEmpty())
                quietElapsed += kWriteBarrierDrainStepMs;
            else
                quietElapsed = 0;

            if (quietElapsed >= kWriteBarrierQuietWindowMs)
                break;

            QThread::msleep(kWriteBarrierDrainStepMs);
            totalElapsed += kWriteBarrierDrainStepMs;
        }

        while (!serial->ReadAll().isEmpty())
        {
        }
    }

    bool IsWriteBarrierBlocking(int index) const
    {
        return writeBarrierActive && index != writeBarrierOwner;
    }

    void BeginWriteBarrier(int ownerIndex)
    {
        if (ownerIndex < 0)
            return;

        EnsureInitialized(ownerIndex + 1);

        if (writeBarrierActive && writeBarrierOwner == ownerIndex)
        {
            writeBarrierIdleChecks = 0;
            return;
        }

        writeBarrierActive = true;
        writeBarrierOwner = ownerIndex;
        writeBarrierIdleChecks = 0;

        for (int i = 0; i < static_cast<int>(sessions.size()); ++i)
        {
            if (i == ownerIndex)
                continue;
            if (sessions[static_cast<size_t>(i)] != nullptr)
                sessions[static_cast<size_t>(i)]->Disconnect();
        }

        // Shared half-duplex line: after forcing disconnects, give bus a short
        // quiet window and drain pending bytes before write command.
        DrainTransportQuietWindow();
    }

    void UpdateWriteBarrier()
    {
        if (!writeBarrierActive)
            return;

        if (writeBarrierOwner < 0 || writeBarrierOwner >= static_cast<int>(sessions.size()))
        {
            writeBarrierActive = false;
            writeBarrierOwner = -1;
            writeBarrierIdleChecks = 0;
            return;
        }

        auto* ownerSession = sessions[static_cast<size_t>(writeBarrierOwner)].get();
        if (ownerSession == nullptr)
        {
            writeBarrierActive = false;
            writeBarrierOwner = -1;
            writeBarrierIdleChecks = 0;
            return;
        }

        const auto ownerState = ownerSession->GetState();
        if (ownerState.Busy)
        {
            writeBarrierIdleChecks = 0;
            return;
        }

        ++writeBarrierIdleChecks;
        if (writeBarrierIdleChecks < kWriteBarrierReleaseIdleChecks)
            return;

        writeBarrierActive = false;
        writeBarrierOwner = -1;
        writeBarrierIdleChecks = 0;
    }

    DeviceSession* SessionAt(int index)
    {
        EnsureInitialized(index + 1);
        if (index < 0 || index >= static_cast<int>(sessions.size()))
            return nullptr;
        return sessions[static_cast<size_t>(index)].get();
    }

    std::unique_ptr<SerialPort> serial;
    std::vector<std::unique_ptr<DeviceSession>> sessions;
    bool writeBarrierActive = false;
    int writeBarrierOwner = -1;
    int writeBarrierIdleChecks = 0;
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

void DeviceBackend::EnsureSnapshotIndex(int index)
{
    if (index < 0)
        return;

    const size_t requiredSize = static_cast<size_t>(index + 1);
    if (stateSnapshot.size() < requiredSize)
    {
        stateSnapshot.resize(requiredSize);
        dataSnapshot.resize(requiredSize);
        protocolSnapshot.resize(requiredSize, ActiveProtocol::Unknown);
        protocolNameSnapshot.resize(requiredSize, "UNKNOWN");
        deprecatedProtocolSnapshot.resize(requiredSize, false);
        capabilitiesSnapshot.resize(requiredSize);
    }
}

void DeviceBackend::MarkBusy(int index)
{
    if (index < 0)
        return;

    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    stateSnapshot[static_cast<size_t>(index)].Busy = true;
}

void DeviceBackend::MarkDisconnected(int index)
{
    if (index < 0)
        return;

    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    const auto i = static_cast<size_t>(index);
    stateSnapshot[i] = domain::DeviceState{};
    dataSnapshot[i].reset();
    protocolSnapshot[i] = ActiveProtocol::Unknown;
    protocolNameSnapshot[i] = "UNKNOWN";
    deprecatedProtocolSnapshot[i] = false;
    capabilitiesSnapshot[i] = DeviceCapabilities{};
}

void DeviceBackend::ScheduleSnapshotRefresh(int index, int remainingAttempts)
{
    if (index < 0)
        return;

    const bool invoked = QMetaObject::invokeMethod(worker, [this, index, remainingAttempts]() {
        const auto state = Impl(worker)->GetState(index);
        auto data = Impl(worker)->Result(index);
        const auto protocol = Impl(worker)->Protocol(index);
        const auto protocolName = Impl(worker)->ProtocolName(index);
        const auto isDeprecated = Impl(worker)->IsDeprecatedProtocol(index);
        const auto capabilities = Impl(worker)->Capabilities(index);

        std::shared_ptr<const domain::SgitemData> dataPtr;
        if (data != nullptr)
            dataPtr = std::make_shared<domain::SgitemData>(*data);

        {
            std::lock_guard<std::mutex> lock(snapshotMutex);
            EnsureSnapshotIndex(index);
            const auto i = static_cast<size_t>(index);
            stateSnapshot[i] = state;
            dataSnapshot[i] = std::move(dataPtr);
            protocolSnapshot[i] = protocol;
            protocolNameSnapshot[i] = protocolName;
            deprecatedProtocolSnapshot[i] = isDeprecated;
            capabilitiesSnapshot[i] = capabilities;
        }

        if (state.Busy && remainingAttempts > 0)
        {
            QTimer::singleShot(10, worker, [this, index, remainingAttempts]() {
                ScheduleSnapshotRefresh(index, remainingAttempts - 1);
            });
        }
    }, Qt::QueuedConnection);

    if (!invoked)
        qWarning() << "DeviceBackend::ScheduleSnapshotRefresh invoke failed";
}

template <typename F>
auto DeviceBackend::Invoke(F&& fn) -> decltype(fn())
{
    using ReturnType = decltype(fn());

    if (QThread::currentThread() == worker->thread())
        return fn();

    if constexpr (std::is_void_v<ReturnType>)
    {
        const bool invoked = QMetaObject::invokeMethod(worker, [call = std::forward<F>(fn)]() mutable {
            call();
        }, Qt::BlockingQueuedConnection);
        if (!invoked)
            qWarning() << "DeviceBackend::Invoke failed for void call";
    }
    else
    {
        std::optional<ReturnType> result;
        const bool invoked = QMetaObject::invokeMethod(worker, [call = std::forward<F>(fn), &result]() mutable {
            result = call();
        }, Qt::BlockingQueuedConnection);
        if (!invoked || !result.has_value())
        {
            qWarning() << "DeviceBackend::Invoke failed for return call";
            if constexpr (std::is_default_constructible_v<ReturnType>)
                return ReturnType{};
        }

        return std::move(*result);
    }
}

void DeviceBackend::InvokeAsync(std::function<void()> fn)
{
    if (QThread::currentThread() == worker->thread())
    {
        fn();
        return;
    }

    pendingAsyncOps.fetch_add(1, std::memory_order_acq_rel);
    const bool invoked = QMetaObject::invokeMethod(worker, [this, call = std::move(fn)]() mutable {
        call();
        pendingAsyncOps.fetch_sub(1, std::memory_order_acq_rel);
    }, Qt::QueuedConnection);
    if (!invoked)
        pendingAsyncOps.fetch_sub(1, std::memory_order_acq_rel);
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
    InvokeAsync([this]() { Impl(worker)->ClosePort(); });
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
    InvokeAsync([this, index]() { Impl(worker)->CloseProtocol(index); });
}

void DeviceBackend::GetData(int index)
{
    MarkBusy(index);
    InvokeAsync([this, index]() { Impl(worker)->GetData(index); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SendData(int index, const domain::SgitemData& data)
{
    MarkBusy(index);
    InvokeAsync([this, index, data]() { Impl(worker)->SendData(index, data); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::ConnectDevice(int index, uint8_t slaveAddr)
{
    MarkBusy(index);
    InvokeAsync([this, index, slaveAddr]() { Impl(worker)->ConnectDevice(index, slaveAddr); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::DisconnectDevice(int index)
{
    MarkDisconnected(index);
    InvokeAsync([this, index]() { Impl(worker)->DisconnectDevice(index); });
}

void DeviceBackend::SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
{
    MarkBusy(index);
    InvokeAsync([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings1(index, gasMix, orgID); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
{
    MarkBusy(index);
    InvokeAsync([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings2(index, gasMix, orgID); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
{
    MarkBusy(index);
    InvokeAsync([this, index, gasMix, orgID]() { Impl(worker)->SetGasMixSettings3(index, gasMix, orgID); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetPrimarySettings(int index, const domain::PrimarySettings& settings)
{
    MarkBusy(index);
    InvokeAsync([this, index, settings]() { Impl(worker)->SetPrimarySettings(index, settings); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetTempCorr(int index, int8_t temp)
{
    MarkBusy(index);
    InvokeAsync([this, index, temp]() { Impl(worker)->SetTempCorr(index, temp); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetTempComp(int index, const domain::TempComp& tempComp)
{
    MarkBusy(index);
    InvokeAsync([this, index, tempComp]() { Impl(worker)->SetTempComp(index, tempComp); });
    ScheduleSnapshotRefresh(index);
}

int DeviceBackend::GetGasType(int index)
{
    return Invoke([this, index]() { return Impl(worker)->GetGasType(index); });
}

void DeviceBackend::ResetDevice(int index)
{
    MarkBusy(index);
    InvokeAsync([this, index]() { Impl(worker)->ResetDevice(index); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::ResetCalibration(int index)
{
    MarkBusy(index);
    InvokeAsync([this, index]() { Impl(worker)->ResetCalibration(index); });
    ScheduleSnapshotRefresh(index);
}

domain::DeviceState DeviceBackend::GetState(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    return stateSnapshot[static_cast<size_t>(index)];
}

std::unique_ptr<domain::SgitemData> DeviceBackend::Result(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    const auto& ptr = dataSnapshot[static_cast<size_t>(index)];
    if (ptr == nullptr)
        return nullptr;
    return std::make_unique<domain::SgitemData>(*ptr);
}

bool DeviceBackend::IsConnected(int index)
{
    return GetState(index).Connected;
}

void DeviceBackend::ResetCounters(int index)
{
    MarkBusy(index);
    InvokeAsync([this, index]() { Impl(worker)->ResetCounters(index); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::ResetTempCorr(int index)
{
    MarkBusy(index);
    InvokeAsync([this, index]() { Impl(worker)->ResetTempCorr(index); });
    ScheduleSnapshotRefresh(index);
}

void DeviceBackend::SetLegacyFallbackEnabled(int index, bool enabled)
{
    InvokeAsync([this, index, enabled]() { Impl(worker)->SetLegacyFallbackEnabled(index, enabled); });
}

ActiveProtocol DeviceBackend::Protocol(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    return protocolSnapshot[static_cast<size_t>(index)];
}

QString DeviceBackend::ProtocolName(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    return protocolNameSnapshot[static_cast<size_t>(index)];
}

bool DeviceBackend::IsDeprecatedProtocol(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    return deprecatedProtocolSnapshot[static_cast<size_t>(index)];
}

DeviceCapabilities DeviceBackend::Capabilities(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    return capabilitiesSnapshot[static_cast<size_t>(index)];
}

DeviceSnapshot DeviceBackend::Snapshot(int index)
{
    ScheduleSnapshotRefresh(index, 1);
    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);

    DeviceSnapshot snapshot;
    const auto i = static_cast<size_t>(index);
    snapshot.state = stateSnapshot[i];
    snapshot.protocol = protocolSnapshot[i];
    snapshot.protocolName = protocolNameSnapshot[i];
    snapshot.isDeprecatedProtocol = deprecatedProtocolSnapshot[i];
    snapshot.capabilities = capabilitiesSnapshot[i];
    if (dataSnapshot[i] != nullptr)
        snapshot.data = dataSnapshot[i];
    return snapshot;
}

bool DeviceBackend::IsAnySessionBusy(int sessionCount)
{
    return Invoke([this, sessionCount]() { return Impl(worker)->IsAnySessionBusy(sessionCount); });
}

bool DeviceBackend::IsTransportIdle(int sessionCount)
{
    if (pendingAsyncOps.load(std::memory_order_acquire) != 0)
        return false;
    return !IsAnySessionBusy(sessionCount);
}

void DeviceBackend::ResetDeviceBroadcast()
{
    Invoke([this]() { Impl(worker)->ResetDeviceBroadcast(); });
}
} // namespace device



