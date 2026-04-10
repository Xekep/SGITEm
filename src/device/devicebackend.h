#ifndef DEVICEBACKEND_H
#define DEVICEBACKEND_H

#include <memory>
#include <optional>
#include <functional>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>
#include <QString>
#include <QObject>
#include <QThread>

#include "device/devicesession.h"
#include "protocol/model/sgitempayload.h"

namespace device
{
class DeviceBackend : public QObject
{
    Q_OBJECT
public:
    explicit DeviceBackend(QObject* parent = nullptr);
    ~DeviceBackend() override;

    bool OpenPort(const QString& portName, uint baudRate = 38400);
    bool IsPortOpen();
    void ClosePort();
    void Shutdown();

    bool OpenProtocol(int index, bool autoReconnect = true);
    bool IsProtocolOpen(int index);
    void CloseProtocol(int index);

    void GetData(int index);
    void SendData(int index, const protocol::model::SgitemData& data);
    void ConnectDevice(int index, uint8_t slaveAddr);
    void DisconnectDevice(int index);
    void SetGasMixSettings1(int index, numeric::fixed gasMix, uint orgID);
    void SetGasMixSettings2(int index, numeric::fixed gasMix, uint orgID);
    void SetGasMixSettings3(int index, numeric::fixed gasMix, uint orgID);
    void SetPrimarySettings(int index, const domain::PrimarySettings& settings);
    void SetTempCorr(int index, int8_t temp);
    void SetTempComp(int index, const domain::TempComp& tempComp);
    int GetGasType(int index);
    void ResetDevice(int index);
    void ResetCalibration(int index);
    domain::DeviceState GetState(int index);
    std::unique_ptr<protocol::model::SgitemData> Result(int index);
    bool IsConnected(int index);
    void ResetCounters(int index);
    void ResetTempCorr(int index);
    void SetLegacyFallbackEnabled(int index, bool enabled);
    ActiveProtocol Protocol(int index);
    QString ProtocolName(int index);
    bool IsDeprecatedProtocol(int index);
    DeviceCapabilities Capabilities(int index);
    DeviceSnapshot Snapshot(int index);
    DeviceSnapshot CachedSnapshot(int index);
    bool IsAnySessionBusy(int sessionCount);
    bool IsTransportIdle(int sessionCount);

    void ResetDeviceBroadcast();

private:
    struct SnapshotSlot
    {
        DeviceSnapshot snapshot{};
        uint64_t operationToken = 0;
        uint64_t pendingRefreshToken = 0;
        bool refreshPending = false;
    };

    template <typename F>
    auto Invoke(F&& fn) -> decltype(fn());
    void InvokeAsync(std::function<void()> fn);
    void StartTrackedAsyncOperation(int index, std::function<void()> fn);
    void EnsureSnapshotIndex(int index);
    bool ShouldRunOperation(int index, uint64_t operationToken) const;
    uint64_t MarkBusy(int index);
    void MarkDisconnected(int index);
    void MarkAllDisconnected();
    void RefreshSnapshotFromWorker(int index, uint64_t operationToken);
    void ScheduleSnapshotRefresh(int index, uint64_t operationToken, int remainingAttempts = 8);
    bool HasBusySnapshot(int sessionCount);

    mutable std::mutex snapshotMutex;
    std::vector<SnapshotSlot> snapshots;
    uint64_t nextSnapshotOperationToken = 1;

    QThread workerThread;
    QObject* worker = nullptr;
    std::atomic<int> pendingAsyncOps{0};
    std::atomic_bool writeBarrierActiveHint{false};
    std::atomic_bool shutdownStarted{false};
};
} // namespace device

#endif // DEVICEBACKEND_H


