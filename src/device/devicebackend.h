#ifndef DEVICEBACKEND_H
#define DEVICEBACKEND_H

#include <memory>
#include <functional>
#include <atomic>
#include <cstdint>
#include <QString>
#include <QObject>
#include <QThread>

#include "device/devicesession.h"
#include "device/devicesnapshotcache.h"
#include "device/sensordiscovery.h"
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
    void ResetDevice(int index, uint8_t address);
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
    bool IsTransportIdle() const;
    void PrepareExclusiveAccess(int index);
    bool StartDiscovery(SensorDiscovery::Completed completed);
    void CancelDiscovery();
    bool IsDiscoveryActive() const { return discoveryActive.load(std::memory_order_acquire); }

    void ResetDeviceBroadcast();

private:
    template <typename F>
    auto Invoke(F&& fn) -> decltype(fn());
    void InvokeAsync(std::function<void()> fn);
    void StartTrackedAsyncOperation(int index, std::function<void()> fn);
    void ScheduleSnapshotRefresh(int index, DeviceSnapshotCache::OperationToken token, int remainingAttempts = 8);

    DeviceSnapshotCache snapshotCache;

    QThread workerThread;
    QObject* worker = nullptr;
    std::atomic<int> pendingAsyncOps{0};
    std::atomic_bool portOpen{false};
    std::atomic_bool transportBusy{false};
    std::atomic_bool discoveryActive{false};
    std::atomic_bool shutdownStarted{false};
};
} // namespace device

#endif // DEVICEBACKEND_H


