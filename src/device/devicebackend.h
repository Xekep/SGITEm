#ifndef DEVICEBACKEND_H
#define DEVICEBACKEND_H

#include <memory>
#include <optional>
#include <functional>
#include <atomic>
#include <mutex>
#include <vector>
#include <QString>
#include <QObject>
#include <QThread>
#include "device/devicesession.h"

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

    bool OpenProtocol(int index, bool autoReconnect = true);
    bool IsProtocolOpen(int index);
    void CloseProtocol(int index);

    void GetData(int index);
    void SendData(int index, const domain::SgitemData& data);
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
    std::unique_ptr<domain::SgitemData> Result(int index);
    bool IsConnected(int index);
    void ResetCounters(int index);
    void ResetTempCorr(int index);
    void SetLegacyFallbackEnabled(int index, bool enabled);
    ActiveProtocol Protocol(int index);
    QString ProtocolName(int index);
    bool IsDeprecatedProtocol(int index);
    DeviceCapabilities Capabilities(int index);
    DeviceSnapshot Snapshot(int index);
    bool IsAnySessionBusy(int sessionCount);
    bool IsTransportIdle(int sessionCount);

    void ResetDeviceBroadcast();

private:
    template <typename F>
    auto Invoke(F&& fn) -> decltype(fn());
    void InvokeAsync(std::function<void()> fn);
    void EnsureSnapshotIndex(int index);
    void MarkBusy(int index);
    void MarkDisconnected(int index);
    void ScheduleSnapshotRefresh(int index, int remainingAttempts = 8);

    mutable std::mutex snapshotMutex;
    std::vector<domain::DeviceState> stateSnapshot;
    std::vector<std::shared_ptr<const domain::SgitemData>> dataSnapshot;
    std::vector<ActiveProtocol> protocolSnapshot;
    std::vector<QString> protocolNameSnapshot;
    std::vector<bool> deprecatedProtocolSnapshot;
    std::vector<DeviceCapabilities> capabilitiesSnapshot;

    QThread workerThread;
    QObject* worker = nullptr;
    std::atomic<int> pendingAsyncOps{0};
};
} // namespace device

#endif // DEVICEBACKEND_H


