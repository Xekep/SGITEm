#include "device/devicebackend.h"

#include <algorithm>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>
#include <QMetaObject>
#include <QObject>
#include <QDebug>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QThread>
#include <QTimer>
#include "device/serialport.h"
#include "protocol/sgitemprotocol.h"

namespace device
{
namespace
{
constexpr int kWriteBarrierReleaseIdleMs = 30;
constexpr int kWriteBarrierDrainStepMs = 20;
constexpr int kWriteBarrierQuietWindowMs = 80;
constexpr int kWriteBarrierDrainMaxMs = 600;
constexpr int kWriteBarrierFinalDrainMaxReads = 8;
constexpr int kBroadcastResetRepeats = 3;
constexpr int kBroadcastResetGapMs = 40;
constexpr int kBroadcastWriteFlushMs = 120;
constexpr int kWorkerShutdownWaitMs = 2000;
constexpr int kSnapshotRefreshRetryMs = 10;

using ProtocolSession = protocol::SgitemProtocol;

qint64 monotonicNowMs()
{
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

class DeviceBackendWorker final : public QObject
{
public:
    DeviceBackendWorker(std::atomic_bool& portOpen,
                        std::atomic_bool& transportBusy,
                        std::function<void()> onPortClosed,
                        std::function<void(int)> onSessionDisconnected)
        : portOpen(portOpen),
          transportBusy(transportBusy),
          onPortClosed(std::move(onPortClosed)),
          onSessionDisconnected(std::move(onSessionDisconnected)),
          transportStateTimer(this)
    {
        transportStateTimer.setInterval(kSnapshotRefreshRetryMs);
        connect(&transportStateTimer, &QTimer::timeout, this, &DeviceBackendWorker::PublishTransportState);
    }

    void PublishTransportState()
    {
        UpdateWriteBarrier();
        const bool busy = writeBarrierOwner >= 0 || std::any_of(sessions.cbegin(), sessions.cend(), [](const auto& session) {
            return session->GetState().Busy;
        });
        transportBusy.store(busy, std::memory_order_release);
        if (busy && !transportStateTimer.isActive())
            transportStateTimer.start();
        else if (!busy)
            transportStateTimer.stop();
    }

    void RequestStop()
    {
        stopRequested.store(true, std::memory_order_release);
    }

    void EnsureInitialized(int minSessionCount = 1)
    {
        if (!serial)
        {
            serial = std::make_unique<SerialPort>();
            connect(serial.get(), &SerialPort::readyRead, &discovery, &SensorDiscovery::ReadAvailable);
            connect(serial.get(), &SerialPort::OpenChanged, this, [this](bool open) {
                portOpen.store(open, std::memory_order_release);
                if (!open)
                {
                    onPortClosed();
                    discovery.Abort();
                }
            });
        }

        if (minSessionCount < 1)
            minSessionCount = 1;

        if (static_cast<int>(sessions.size()) < minSessionCount)
        {
            sessions.reserve(static_cast<size_t>(minSessionCount));
            while (static_cast<int>(sessions.size()) < minSessionCount)
                sessions.push_back(std::make_unique<ProtocolSession>());
        }
    }

    bool OpenPort(const QString& portName, uint baudRate)
    {
        EnsureInitialized();
        stopRequested.store(false, std::memory_order_release);
        if (serial->IsOpen())
            return true;
        CloseProtocols();
        return serial->Open(portName, baudRate);
    }

    void ClosePort()
    {
        RequestStop();
        discovery.Abort();
        CloseProtocols();
        if (serial && serial->IsOpen())
            serial->Close();
    }

    void StartDiscovery(SensorDiscovery::Completed completed)
    {
        UpdateWriteBarrier();
        if (!serial || !serial->IsOpen() || stopRequested.load(std::memory_order_acquire) || writeBarrierOwner >= 0)
        {
            completed(std::nullopt);
            return;
        }
        DisconnectOtherSessions(-1);
        discovery.Start(*serial, std::move(completed));
    }

    void CancelDiscovery()
    {
        discovery.Cancel();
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

    void CloseProtocol(int index)
    {
        UpdateWriteBarrier();
        if (auto* session = SessionAt(index))
            session->CloseProtocol();
        PublishTransportState();
    }

    void GetData(int index)
    {
        InvokeSessionRead(index, true, [](ProtocolSession& session) { session.GetData(); });
    }

    void SendData(int index, const protocol::model::SgitemData& data)
    {
        InvokeSessionWrite(index, [&data](ProtocolSession& session) { session.SendData(data); });
    }

    void ConnectDevice(int index, uint8_t slaveAddr)
    {
        InvokeSessionRead(index, true, [slaveAddr](ProtocolSession& session) { session.Connect(slaveAddr); });
    }

    void DisconnectDevice(int index)
    {
        UpdateWriteBarrier();
        if (auto* session = SessionAt(index))
        {
            const bool wasBusy = session->GetState().Busy;
            session->Disconnect();
            // If we interrupted an in-flight exchange on the shared half-duplex line,
            // drain trailing bytes before another polling session starts using the bus.
            if (wasBusy)
                DrainTransportQuietWindow();
        }
    }

    void SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](ProtocolSession& session) {
            session.SetGasMixSettings1(gasMix, orgID);
        });
    }

    void SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](ProtocolSession& session) {
            session.SetGasMixSettings2(gasMix, orgID);
        });
    }

    void SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
    {
        InvokeSessionWrite(index, [gasMix, orgID](ProtocolSession& session) {
            session.SetGasMixSettings3(gasMix, orgID);
        });
    }

    void SetPrimarySettings(int index, const domain::PrimarySettings& settings)
    {
        InvokeSessionWrite(index, [&settings](ProtocolSession& session) { session.SetPrimarySettings(settings); });
    }

    void SetTempCorr(int index, int8_t temp)
    {
        InvokeSessionWrite(index, [temp](ProtocolSession& session) { session.SetTempCorr(temp); });
    }

    void SetTempComp(int index, const domain::TempComp& tempComp)
    {
        InvokeSessionWrite(index, [&tempComp](ProtocolSession& session) { session.SetTempComp(tempComp); });
    }

    void ResetDevice(int index, uint8_t address)
    {
        InvokeSessionWrite(index, [address](ProtocolSession& session) { session.ResetDevice(address); });
    }

    void ResetCalibration(int index)
    {
        InvokeSessionWrite(index, [](ProtocolSession& session) { session.ResetCalibration(); });
    }

    bool IsConnected(int index)
    {
        return QuerySession(index, false, [](ProtocolSession& session) { return session.IsConnected(); });
    }

    void ResetCounters(int index)
    {
        InvokeSessionWrite(index, [](ProtocolSession& session) { session.ResetCounters(); });
    }

    void ResetTempCorr(int index)
    {
        InvokeSessionWrite(index, [](ProtocolSession& session) { session.ResetTempCorr(); });
    }

    void SetLegacyFallbackEnabled(int index, bool enabled)
    {
        InvokeSessionRead(index, false, [enabled](ProtocolSession& session) {
            session.SetLegacyFallbackEnabled(enabled);
        });
    }

    DeviceSnapshot Snapshot(int index)
    {
        return QuerySession(index, DeviceSnapshot{}, [](ProtocolSession& session) {
            return session.Snapshot();
        });
    }

    void PrepareExclusiveAccess(int index)
    {
        UpdateWriteBarrier();
        if (index >= 0 && static_cast<size_t>(index) < sessions.size() &&
            !IsWriteBarrierBlocking(index) && DisconnectOtherSessions(index))
            DrainTransportQuietWindow();
    }

    void ResetDeviceBroadcast()
    {
        UpdateWriteBarrier();
        EnsureInitialized();
        if (stopRequested.load(std::memory_order_acquire))
            return;

        for (auto& session : sessions)
        {
            if (stopRequested.load(std::memory_order_acquire))
                return;
            if (session != nullptr)
                session->Disconnect();
        }
        DrainTransportQuietWindow();
        if (stopRequested.load(std::memory_order_acquire))
            return;

        if (serial && serial->IsOpen())
        {
            for (int i = 0; i < kBroadcastResetRepeats; ++i)
            {
                if (stopRequested.load(std::memory_order_acquire))
                    return;
                ProtocolSession::ResetDeviceBroadcast(*serial);
                serial->WaitForBytesWritten(kBroadcastWriteFlushMs);
                if (stopRequested.load(std::memory_order_acquire))
                    return;
                if (i + 1 < kBroadcastResetRepeats)
                    SleepInterruptible(kBroadcastResetGapMs);
            }
        }
    }

    void Shutdown()
    {
        ClosePort();
        sessions.clear();
        serial.reset();
    }

private:
    void CloseProtocols()
    {
        for (auto& session : sessions)
            session->CloseProtocol();
        writeBarrierOwner = -1;
        PublishTransportState();
    }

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
        auto* session = SessionAt(index);
        if (session == nullptr)
            return;
        if (!serial->IsOpen() || stopRequested.load(std::memory_order_acquire))
        {
            session->RejectWrite(domain::DeviceOpResult::TransportError);
            return;
        }
        if (IsWriteBarrierBlocking(index))
        {
            session->RejectWrite(domain::DeviceOpResult::Busy);
            return;
        }
        BeginWriteBarrier(index);
        if (!serial->IsOpen() || stopRequested.load(std::memory_order_acquire))
        {
            session->RejectWrite(domain::DeviceOpResult::TransportError);
            return;
        }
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

        const QDeadlineTimer deadline(kWriteBarrierDrainMaxMs, Qt::PreciseTimer);
        QElapsedTimer quiet;
        quiet.start();
        while (!deadline.hasExpired() && serial->IsOpen() &&
               !stopRequested.load(std::memory_order_acquire))
        {
            if (!serial->ReadAll().isEmpty())
                quiet.restart();

            const auto waitMs = std::min<qint64>({kWriteBarrierDrainStepMs, deadline.remainingTime(),
                                                kWriteBarrierQuietWindowMs - quiet.elapsed()});
            if (waitMs <= 0)
                break;
            if (serial->WaitForReadyRead(static_cast<int>(waitMs)))
                quiet.restart();
        }

        int trailingDrainReads = 0;
        while (trailingDrainReads < kWriteBarrierFinalDrainMaxReads &&
               !deadline.hasExpired() && serial->IsOpen() && !stopRequested.load(std::memory_order_acquire))
        {
            if (serial->ReadAll().isEmpty())
                break;
            ++trailingDrainReads;
            SleepInterruptible(static_cast<int>(std::min<qint64>(kWriteBarrierDrainStepMs, deadline.remainingTime())));
        }
    }

    void SleepInterruptible(int totalMs)
    {
        int elapsed = 0;
        while (elapsed < totalMs && !stopRequested.load(std::memory_order_acquire))
        {
            const int step = std::min(kWriteBarrierDrainStepMs, totalMs - elapsed);
            QThread::msleep(static_cast<unsigned long>(step));
            elapsed += step;
        }
    }

    bool IsWriteBarrierBlocking(int index) const
    {
        return writeBarrierOwner >= 0 && index != writeBarrierOwner;
    }

    void BeginWriteBarrier(int ownerIndex)
    {
        if (ownerIndex < 0)
            return;

        EnsureInitialized(ownerIndex + 1);

        writeBarrierReleaseAtMs = 0;
        if (writeBarrierOwner == ownerIndex)
            return;

        writeBarrierOwner = ownerIndex;
        DisconnectOtherSessions(ownerIndex);
        DrainTransportQuietWindow();
    }

    bool DisconnectOtherSessions(int ownerIndex)
    {
        bool interrupted = false;
        for (int i = 0; i < static_cast<int>(sessions.size()); ++i)
        {
            if (i == ownerIndex)
                continue;
            auto& session = sessions[static_cast<size_t>(i)];
            interrupted |= session->GetState().Busy;
            session->Disconnect();
            onSessionDisconnected(i);
        }
        return interrupted;
    }

    void UpdateWriteBarrier()
    {
        if (writeBarrierOwner < 0)
            return;

        if (sessions[static_cast<size_t>(writeBarrierOwner)]->GetState().Busy)
        {
            writeBarrierReleaseAtMs = 0;
            return;
        }

        const auto now = monotonicNowMs();
        if (writeBarrierReleaseAtMs == 0)
            writeBarrierReleaseAtMs = now + kWriteBarrierReleaseIdleMs;
        else if (now >= writeBarrierReleaseAtMs)
            writeBarrierOwner = -1;
    }

    ProtocolSession* SessionAt(int index)
    {
        EnsureInitialized(index + 1);
        if (index < 0 || index >= static_cast<int>(sessions.size()))
            return nullptr;
        return sessions[static_cast<size_t>(index)].get();
    }

    std::unique_ptr<SerialPort> serial;
    SensorDiscovery discovery{this};
    std::vector<std::unique_ptr<ProtocolSession>> sessions;
    int writeBarrierOwner = -1;
    qint64 writeBarrierReleaseAtMs = 0;
    std::atomic_bool stopRequested{false};
    std::atomic_bool& portOpen;
    std::atomic_bool& transportBusy;
    std::function<void()> onPortClosed;
    std::function<void(int)> onSessionDisconnected;
    QTimer transportStateTimer;
};

DeviceBackendWorker* Impl(QObject* worker)
{
    return static_cast<DeviceBackendWorker*>(worker);
}
}

DeviceBackend::DeviceBackend(QObject* parent)
    : QObject(parent)
{
    worker = new DeviceBackendWorker(portOpen, transportBusy,
        [this]() { snapshotCache.MarkAllDisconnected(domain::DeviceOpResult::TransportError); },
        [this](int index) { snapshotCache.MarkDisconnected(index); });
    worker->moveToThread(&workerThread);
    connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread.start();
}

DeviceBackend::~DeviceBackend()
{
    Shutdown();
}

DeviceSnapshot DeviceBackend::CachedSnapshot(int index)
{
    auto result = snapshotCache.Read(index);
    if (result.refreshToken)
        ScheduleSnapshotRefresh(index, *result.refreshToken, 1);
    return std::move(result.snapshot);
}

void DeviceBackend::ScheduleSnapshotRefresh(int index, DeviceSnapshotCache::OperationToken token, int remainingAttempts)
{
    if (index < 0)
        return;
    const bool invoked = QMetaObject::invokeMethod(worker, [this, index, token, remainingAttempts]() {
        const bool retry = snapshotCache.PublishRefresh(index, token, Impl(worker)->Snapshot(index),
                                                        remainingAttempts > 0);
        if (retry)
        {
            QTimer::singleShot(kSnapshotRefreshRetryMs, worker, [this, index, token, remainingAttempts]() {
                ScheduleSnapshotRefresh(index, token, remainingAttempts - 1);
            });
        }
    }, Qt::QueuedConnection);

    if (!invoked)
    {
        snapshotCache.ClearFailedRefresh(index, token);
        qWarning() << "DeviceBackend::ScheduleSnapshotRefresh invoke failed";
    }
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
    if (shutdownStarted.load(std::memory_order_acquire))
        return;
    if (QThread::currentThread() == worker->thread())
    {
        fn();
        Impl(worker)->PublishTransportState();
        return;
    }

    pendingAsyncOps.fetch_add(1, std::memory_order_acq_rel);
    const bool invoked = QMetaObject::invokeMethod(worker, [this, call = std::move(fn)]() mutable {
        call();
        Impl(worker)->PublishTransportState();
        pendingAsyncOps.fetch_sub(1, std::memory_order_acq_rel);
    }, Qt::QueuedConnection);
    if (!invoked)
        pendingAsyncOps.fetch_sub(1, std::memory_order_acq_rel);
}

void DeviceBackend::StartTrackedAsyncOperation(int index, std::function<void()> fn)
{
    if (shutdownStarted.load(std::memory_order_acquire) || IsDiscoveryActive())
        return;

    const auto operationToken = snapshotCache.MarkBusy(index);
    InvokeAsync([this, index, operationToken, call = std::move(fn)]() mutable {
        if (shutdownStarted.load(std::memory_order_acquire) || !snapshotCache.IsCurrentOperation(index, operationToken))
            return;
        call();
        ScheduleSnapshotRefresh(index, operationToken, 8);
    });
}

bool DeviceBackend::OpenPort(const QString& portName, uint baudRate)
{
    if (shutdownStarted.load(std::memory_order_acquire))
        return false;
    return Invoke([this, &portName, baudRate]() { return Impl(worker)->OpenPort(portName, baudRate); });
}

bool DeviceBackend::IsPortOpen()
{
    return portOpen.load(std::memory_order_acquire);
}

void DeviceBackend::ClosePort()
{
    if (shutdownStarted.load(std::memory_order_acquire))
        return;
    Impl(worker)->RequestStop();
    snapshotCache.MarkAllDisconnected();
    Invoke([this]() { Impl(worker)->ClosePort(); });
}

void DeviceBackend::Shutdown()
{
    if (shutdownStarted.exchange(true, std::memory_order_acq_rel))
        return;

    snapshotCache.MarkAllDisconnected();

    if (worker != nullptr && workerThread.isRunning())
    {
        Impl(worker)->RequestStop();
        Invoke([this]() { Impl(worker)->Shutdown(); });
    }

    workerThread.quit();
    if (!workerThread.wait(kWorkerShutdownWaitMs))
    {
        qWarning() << "DeviceBackend worker did not stop in time; waiting for orderly shutdown";
        workerThread.requestInterruption();
        workerThread.quit();
        workerThread.wait();
    }
}

bool DeviceBackend::OpenProtocol(int index, bool autoReconnect)
{
    if (index < 0 || shutdownStarted.load(std::memory_order_acquire))
        return false;
    return Invoke([this, index, autoReconnect]() {
        if (!Impl(worker)->OpenProtocol(index, autoReconnect))
            return false;
        snapshotCache.MarkProtocolOpen(index);
        return true;
    });
}

bool DeviceBackend::IsProtocolOpen(int index)
{
    return snapshotCache.IsProtocolOpen(index, portOpen);
}

void DeviceBackend::CloseProtocol(int index)
{
    if (shutdownStarted.load(std::memory_order_acquire))
        return;
    snapshotCache.MarkDisconnected(index, true);
    Invoke([this, index]() { Impl(worker)->CloseProtocol(index); });
}

void DeviceBackend::GetData(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->GetData(index); });
}

void DeviceBackend::SendData(int index, const protocol::model::SgitemData& data)
{
    StartTrackedAsyncOperation(index, [this, index, data]() { Impl(worker)->SendData(index, data); });
}

void DeviceBackend::ConnectDevice(int index, uint8_t slaveAddr)
{
    StartTrackedAsyncOperation(index, [this, index, slaveAddr]() { Impl(worker)->ConnectDevice(index, slaveAddr); });
}

void DeviceBackend::DisconnectDevice(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->DisconnectDevice(index); });
}

void DeviceBackend::SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID)
{
    StartTrackedAsyncOperation(index, [this, index, gasMix, orgID]() {
        Impl(worker)->SetGasMixSettings1(index, gasMix, orgID);
    });
}

void DeviceBackend::SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID)
{
    StartTrackedAsyncOperation(index, [this, index, gasMix, orgID]() {
        Impl(worker)->SetGasMixSettings2(index, gasMix, orgID);
    });
}

void DeviceBackend::SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID)
{
    StartTrackedAsyncOperation(index, [this, index, gasMix, orgID]() {
        Impl(worker)->SetGasMixSettings3(index, gasMix, orgID);
    });
}

void DeviceBackend::SetPrimarySettings(int index, const domain::PrimarySettings& settings)
{
    StartTrackedAsyncOperation(index, [this, index, settings]() {
        Impl(worker)->SetPrimarySettings(index, settings);
    });
}

void DeviceBackend::SetTempCorr(int index, int8_t temp)
{
    StartTrackedAsyncOperation(index, [this, index, temp]() { Impl(worker)->SetTempCorr(index, temp); });
}

void DeviceBackend::SetTempComp(int index, const domain::TempComp& tempComp)
{
    StartTrackedAsyncOperation(index, [this, index, tempComp]() {
        Impl(worker)->SetTempComp(index, tempComp);
    });
}

int DeviceBackend::GetGasType(int index)
{
    const auto snapshot = CachedSnapshot(index);
    return snapshot.data != nullptr ? snapshot.data->Type.SensorType : 0;
}

void DeviceBackend::ResetDevice(int index, uint8_t address)
{
    StartTrackedAsyncOperation(index, [this, index, address]() { Impl(worker)->ResetDevice(index, address); });
}

void DeviceBackend::ResetCalibration(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->ResetCalibration(index); });
}

domain::DeviceState DeviceBackend::GetState(int index)
{
    return CachedSnapshot(index).state;
}

std::unique_ptr<protocol::model::SgitemData> DeviceBackend::Result(int index)
{
    const auto snapshot = CachedSnapshot(index);
    if (snapshot.data == nullptr)
        return nullptr;
    return std::make_unique<protocol::model::SgitemData>(*snapshot.data);
}

bool DeviceBackend::IsConnected(int index)
{
    return GetState(index).Connected;
}

void DeviceBackend::ResetCounters(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->ResetCounters(index); });
}

void DeviceBackend::ResetTempCorr(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->ResetTempCorr(index); });
}

void DeviceBackend::SetLegacyFallbackEnabled(int index, bool enabled)
{
    InvokeAsync([this, index, enabled]() { Impl(worker)->SetLegacyFallbackEnabled(index, enabled); });
}

ActiveProtocol DeviceBackend::Protocol(int index)
{
    return CachedSnapshot(index).protocol;
}

QString DeviceBackend::ProtocolName(int index)
{
    return CachedSnapshot(index).protocolName;
}

bool DeviceBackend::IsDeprecatedProtocol(int index)
{
    return CachedSnapshot(index).isDeprecatedProtocol;
}

DeviceCapabilities DeviceBackend::Capabilities(int index)
{
    return CachedSnapshot(index).capabilities;
}

DeviceSnapshot DeviceBackend::Snapshot(int index)
{
    return CachedSnapshot(index);
}

bool DeviceBackend::IsTransportIdle() const
{
    return !IsDiscoveryActive() && pendingAsyncOps.load(std::memory_order_acquire) == 0 &&
           !transportBusy.load(std::memory_order_acquire);
}

bool DeviceBackend::StartDiscovery(SensorDiscovery::Completed completed)
{
    if (shutdownStarted.load(std::memory_order_acquire) || !IsPortOpen() ||
        discoveryActive.exchange(true, std::memory_order_acq_rel))
        return false;

    InvokeAsync([this, completed = std::move(completed)]() mutable {
        Impl(worker)->StartDiscovery([this, completed = std::move(completed)](auto result) mutable {
            QMetaObject::invokeMethod(this, [this, completed = std::move(completed), result = std::move(result)]() mutable {
                discoveryActive.store(false, std::memory_order_release);
                completed(std::move(result));
            }, Qt::QueuedConnection);
        });
    });
    return true;
}

void DeviceBackend::CancelDiscovery()
{
    if (IsDiscoveryActive())
        InvokeAsync([this]() { Impl(worker)->CancelDiscovery(); });
}

void DeviceBackend::PrepareExclusiveAccess(int index)
{
    if (!IsDiscoveryActive())
        InvokeAsync([this, index]() { Impl(worker)->PrepareExclusiveAccess(index); });
}

void DeviceBackend::ResetDeviceBroadcast()
{
    if (!IsDiscoveryActive())
        InvokeAsync([this]() { Impl(worker)->ResetDeviceBroadcast(); });
}
} // namespace device



