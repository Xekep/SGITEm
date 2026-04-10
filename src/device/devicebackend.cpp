#include "device/devicebackend.h"

#include <algorithm>
#include <optional>
#include <type_traits>
#include <utility>
#include <QMetaObject>
#include <QObject>
#include <QDebug>
#include <QElapsedTimer>
#include <QThread>
#include <QTimer>
#include "device/serialport.h"
#include "protocol/sgitemprotocol.h"

namespace device
{
namespace
{
constexpr int kWriteBarrierReleaseIdleChecks = 3;
constexpr int kWriteBarrierDrainStepMs = 20;
constexpr int kWriteBarrierQuietWindowMs = 120;
constexpr int kWriteBarrierDrainMaxMs = 1200;
constexpr int kWriteBarrierFinalDrainMaxReads = 8;
constexpr int kBroadcastResetRepeats = 3;
constexpr int kBroadcastResetGapMs = 40;
constexpr int kBroadcastWriteFlushMs = 120;
constexpr int kWorkerShutdownWaitMs = 2000;
constexpr int kWorkerTerminateWaitMs = 800;
constexpr int kSnapshotRefreshRetryMs = 10;

using ProtocolSession = protocol::SgitemProtocol;

qint64 monotonicNowMs()
{
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

bool hasThreshold2OrOverload(const DeviceSnapshot& snapshot)
{
    return snapshot.data != nullptr &&
           (snapshot.data->iFlags.Threshold2 || snapshot.data->iFlags.Overload);
}

void updateTripTiming(DeviceSnapshot& next, const DeviceSnapshot& previous)
{
    const bool tripActive = hasThreshold2OrOverload(next);
    next.threshold2OrOverloadActive = tripActive;

    if (!tripActive)
    {
        next.threshold2OrOverloadStartedMonotonicMs = 0;
        return;
    }

    if (previous.threshold2OrOverloadActive && previous.threshold2OrOverloadStartedMonotonicMs > 0)
    {
        next.threshold2OrOverloadStartedMonotonicMs = previous.threshold2OrOverloadStartedMonotonicMs;
        return;
    }

    next.threshold2OrOverloadStartedMonotonicMs = monotonicNowMs();
}

class DeviceBackendWorker final : public QObject
{
public:
    explicit DeviceBackendWorker(std::function<void(bool)> writeBarrierStateChanged = {})
        : writeBarrierStateChanged_(std::move(writeBarrierStateChanged))
    {
    }

    void RequestStop()
    {
        stopRequested.store(true, std::memory_order_release);
    }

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
                sessions.push_back(std::make_unique<ProtocolSession>());
        }
    }

    bool OpenPort(const QString& portName, uint baudRate)
    {
        EnsureInitialized();
        stopRequested.store(false, std::memory_order_release);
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
        RequestStop();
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

    int GetGasType(int index)
    {
        return QuerySession(index, 0, [](ProtocolSession& session) { return session.GetGasType(); });
    }

    void ResetDevice(int index)
    {
        InvokeSessionWrite(index, [](ProtocolSession& session) { session.ResetDevice(); });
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
        RequestStop();
        writeBarrierActive = false;
        writeBarrierOwner = -1;
        writeBarrierIdleChecks = 0;
        ReportWriteBarrierState(false);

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
        while (totalElapsed < kWriteBarrierDrainMaxMs &&
               !stopRequested.load(std::memory_order_acquire))
        {
            const QByteArray pending = serial->ReadAll();
            if (!pending.isEmpty())
            {
                quietElapsed = 0;
            }
            else
            {
                const bool ready = serial->WaitForReadyRead(kWriteBarrierDrainStepMs);
                totalElapsed += kWriteBarrierDrainStepMs;
                quietElapsed = ready ? 0 : (quietElapsed + kWriteBarrierDrainStepMs);
            }

            if (quietElapsed >= kWriteBarrierQuietWindowMs)
                break;
        }

        int trailingDrainReads = 0;
        while (trailingDrainReads < kWriteBarrierFinalDrainMaxReads &&
               !stopRequested.load(std::memory_order_acquire))
        {
            if (serial->ReadAll().isEmpty())
                break;
            ++trailingDrainReads;
            SleepInterruptible(kWriteBarrierDrainStepMs);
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
        ReportWriteBarrierState(true);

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
            ReportWriteBarrierState(false);
            return;
        }

        auto* ownerSession = sessions[static_cast<size_t>(writeBarrierOwner)].get();
        if (ownerSession == nullptr)
        {
            writeBarrierActive = false;
            writeBarrierOwner = -1;
            writeBarrierIdleChecks = 0;
            ReportWriteBarrierState(false);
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
        ReportWriteBarrierState(false);
    }

    ProtocolSession* SessionAt(int index)
    {
        EnsureInitialized(index + 1);
        if (index < 0 || index >= static_cast<int>(sessions.size()))
            return nullptr;
        return sessions[static_cast<size_t>(index)].get();
    }

    std::unique_ptr<SerialPort> serial;
    std::vector<std::unique_ptr<ProtocolSession>> sessions;
    bool writeBarrierActive = false;
    bool reportedWriteBarrierActive = false;
    int writeBarrierOwner = -1;
    int writeBarrierIdleChecks = 0;
    std::atomic_bool stopRequested{false};
    std::function<void(bool)> writeBarrierStateChanged_;

    void ReportWriteBarrierState(bool active)
    {
        if (reportedWriteBarrierActive == active)
            return;

        reportedWriteBarrierActive = active;
        if (writeBarrierStateChanged_ != nullptr)
            writeBarrierStateChanged_(active);
    }
};

DeviceBackendWorker* Impl(QObject* worker)
{
    return static_cast<DeviceBackendWorker*>(worker);
}
}

DeviceBackend::DeviceBackend(QObject* parent)
    : QObject(parent)
{
    worker = new DeviceBackendWorker([this](bool active) {
        writeBarrierActiveHint.store(active, std::memory_order_release);
    });
    worker->moveToThread(&workerThread);
    connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread.start();
}

DeviceBackend::~DeviceBackend()
{
    Shutdown();
}

void DeviceBackend::EnsureSnapshotIndex(int index)
{
    if (index < 0)
        return;

    const size_t requiredSize = static_cast<size_t>(index + 1);
    if (snapshots.size() < requiredSize)
        snapshots.resize(requiredSize);
}

bool DeviceBackend::ShouldRunOperation(int index, uint64_t operationToken) const
{
    if (shutdownStarted.load(std::memory_order_acquire) || index < 0)
        return false;

    std::lock_guard<std::mutex> lock(snapshotMutex);
    if (static_cast<size_t>(index) >= snapshots.size())
        return false;
    return snapshots[static_cast<size_t>(index)].operationToken == operationToken;
}

DeviceSnapshot DeviceBackend::CachedSnapshot(int index)
{
    if (index < 0)
        return {};

    DeviceSnapshot snapshot;
    bool shouldRefresh = false;
    uint64_t operationToken = 0;
    {
        std::lock_guard<std::mutex> lock(snapshotMutex);
        EnsureSnapshotIndex(index);
        auto& slot = snapshots[static_cast<size_t>(index)];
        snapshot = slot.snapshot;

        if (slot.snapshot.state.Busy && !slot.refreshPending)
        {
            slot.refreshPending = true;
            slot.pendingRefreshToken = slot.operationToken;
            shouldRefresh = true;
            operationToken = slot.operationToken;
        }
    }

    if (shouldRefresh)
        ScheduleSnapshotRefresh(index, operationToken, 1);
    return snapshot;
}

uint64_t DeviceBackend::MarkBusy(int index)
{
    if (index < 0)
        return 0;

    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    auto& slot = snapshots[static_cast<size_t>(index)];
    slot.operationToken = nextSnapshotOperationToken++;
    slot.pendingRefreshToken = 0;
    slot.refreshPending = false;
    slot.snapshot.state.Busy = true;
    return slot.operationToken;
}

void DeviceBackend::MarkDisconnected(int index)
{
    if (index < 0)
        return;

    std::lock_guard<std::mutex> lock(snapshotMutex);
    EnsureSnapshotIndex(index);
    auto& slot = snapshots[static_cast<size_t>(index)];
    slot.snapshot = DeviceSnapshot{};
    slot.operationToken = nextSnapshotOperationToken++;
    slot.pendingRefreshToken = 0;
    slot.refreshPending = false;
}

void DeviceBackend::MarkAllDisconnected()
{
    std::lock_guard<std::mutex> lock(snapshotMutex);
    for (auto& slot : snapshots)
    {
        slot.snapshot = DeviceSnapshot{};
        slot.operationToken = nextSnapshotOperationToken++;
        slot.pendingRefreshToken = 0;
        slot.refreshPending = false;
    }
}

void DeviceBackend::RefreshSnapshotFromWorker(int index, uint64_t operationToken)
{
    if (index < 0)
        return;

    auto snapshot = Impl(worker)->Snapshot(index);

    {
        std::lock_guard<std::mutex> lock(snapshotMutex);
        EnsureSnapshotIndex(index);
        auto& slot = snapshots[static_cast<size_t>(index)];
        if (slot.operationToken != operationToken)
            return;
        updateTripTiming(snapshot, slot.snapshot);
        slot.snapshot = std::move(snapshot);
        slot.pendingRefreshToken = 0;
        slot.refreshPending = false;
    }
}

bool DeviceBackend::HasBusySnapshot(int sessionCount)
{
    const int count = std::max(0, sessionCount);
    for (int i = 0; i < count; ++i)
    {
        if (CachedSnapshot(i).state.Busy)
            return true;
    }
    return false;
}

void DeviceBackend::ScheduleSnapshotRefresh(int index, uint64_t operationToken, int remainingAttempts)
{
    if (index < 0)
        return;

    const bool invoked = QMetaObject::invokeMethod(worker, [this, index, operationToken, remainingAttempts]() {
        auto snapshot = Impl(worker)->Snapshot(index);
        bool scheduleRetry = false;

        {
            std::lock_guard<std::mutex> lock(snapshotMutex);
            EnsureSnapshotIndex(index);
            auto& slot = snapshots[static_cast<size_t>(index)];
            if (slot.operationToken != operationToken)
                return;

            updateTripTiming(snapshot, slot.snapshot);
            slot.snapshot = std::move(snapshot);
            scheduleRetry = slot.snapshot.state.Busy && remainingAttempts > 0;
            if (scheduleRetry)
            {
                slot.pendingRefreshToken = operationToken;
                slot.refreshPending = true;
            }
            else
            {
                slot.pendingRefreshToken = 0;
                slot.refreshPending = false;
            }
        }

        if (scheduleRetry)
        {
            QTimer::singleShot(kSnapshotRefreshRetryMs, worker, [this, index, operationToken, remainingAttempts]() {
                ScheduleSnapshotRefresh(index, operationToken, remainingAttempts - 1);
            });
        }
    }, Qt::QueuedConnection);

    if (!invoked)
    {
        {
            std::lock_guard<std::mutex> lock(snapshotMutex);
            EnsureSnapshotIndex(index);
            auto& slot = snapshots[static_cast<size_t>(index)];
            if (slot.pendingRefreshToken == operationToken)
            {
                slot.pendingRefreshToken = 0;
                slot.refreshPending = false;
            }
        }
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

void DeviceBackend::StartTrackedAsyncOperation(int index, std::function<void()> fn)
{
    if (shutdownStarted.load(std::memory_order_acquire))
        return;

    const uint64_t operationToken = MarkBusy(index);
    InvokeAsync([this, index, operationToken, call = std::move(fn)]() mutable {
        if (!ShouldRunOperation(index, operationToken))
            return;
        call();
        ScheduleSnapshotRefresh(index, operationToken, 8);
    });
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
    if (shutdownStarted.load(std::memory_order_acquire))
        return;
    MarkAllDisconnected();
    writeBarrierActiveHint.store(false, std::memory_order_release);
    InvokeAsync([this]() { Impl(worker)->ClosePort(); });
}

void DeviceBackend::Shutdown()
{
    if (shutdownStarted.exchange(true, std::memory_order_acq_rel))
        return;

    MarkAllDisconnected();
    writeBarrierActiveHint.store(false, std::memory_order_release);

    if (worker == nullptr)
        return;

    Impl(worker)->RequestStop();

    if (!workerThread.isRunning())
        return;

    const bool shutdownQueued = QMetaObject::invokeMethod(worker, [this]() {
        Impl(worker)->Shutdown();
    }, Qt::QueuedConnection);
    if (!shutdownQueued)
        qWarning() << "DeviceBackend failed to queue worker shutdown";

    workerThread.quit();
    if (workerThread.wait(kWorkerShutdownWaitMs))
        return;

    qWarning() << "DeviceBackend worker did not stop in time; forcing shutdown";
    Impl(worker)->RequestStop();
    workerThread.requestInterruption();
    workerThread.quit();
    if (workerThread.wait(kWorkerTerminateWaitMs))
        return;

    workerThread.terminate();
    if (!workerThread.wait(kWorkerTerminateWaitMs))
        qWarning() << "DeviceBackend worker termination timed out";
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
    if (shutdownStarted.load(std::memory_order_acquire))
        return;
    MarkDisconnected(index);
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
    return Invoke([this, index]() { return Impl(worker)->GetGasType(index); });
}

void DeviceBackend::ResetDevice(int index)
{
    StartTrackedAsyncOperation(index, [this, index]() { Impl(worker)->ResetDevice(index); });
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

bool DeviceBackend::IsAnySessionBusy(int sessionCount)
{
    return HasBusySnapshot(sessionCount);
}

bool DeviceBackend::IsTransportIdle(int sessionCount)
{
    if (pendingAsyncOps.load(std::memory_order_acquire) != 0)
        return false;
    if (writeBarrierActiveHint.load(std::memory_order_acquire))
        return false;
    return !HasBusySnapshot(sessionCount);
}

void DeviceBackend::ResetDeviceBroadcast()
{
    InvokeAsync([this]() { Impl(worker)->ResetDeviceBroadcast(); });
}
} // namespace device



