#ifndef SGITEMPROTOCOL_H
#define SGITEMPROTOCOL_H

#include <QObject>
#include <atomic>
#include <mutex>
#include <memory>
#include <array>
#include <optional>
#include <vector>
#include "protocol/modern/modbusprotocol.h"
#include "protocol/legacy/legacyprotocol.h"
#include "protocol/legacy/legacywriteflow.h"
#include "protocol/legacy/legacywritehelpers.h"
#include "protocol/protocolhandler.h"
#include "protocol/protocolreadcycle.h"
#include "protocol/protocolsessionstate.h"
#include "protocol/sgitemwriteplanner.h"
#include "protocol/protocolcodec.h"
#include "domain/sgitem.h"
#include "device/devicesnapshot.h"
#include "device/protocolinfo.h"

namespace protocol
{
class SgitemProtocol : public QObject
{
    Q_OBJECT
public:
    SgitemProtocol();
    ~SgitemProtocol();
    bool OpenProtocol(device::Port* port, bool autoReconnect = true);
    bool IsOpen() { return modbus.IsOpen(); };
    void CloseProtocol();
    void GetData();
    void SendData(const protocol::model::SgitemData& data);
    void Connect(uint8_t slaveAddr);
    void Disconnect();
    void SetGasMixSettings1(numeric::fixed gasMix, uint orgID);
    void SetGasMixSettings2(numeric::fixed gasMix, uint orgID);
    void SetGasMixSettings3(numeric::fixed gasMix, uint orgID);
    void SetPrimarySettings(const domain::PrimarySettings& settings);
    void SetTempCorr(int8_t temp);
    void SetTempComp(const domain::TempComp& tempComp);
    int GetGasType();
    void ResetDevice();
    static void ResetDeviceBroadcast(device::Port& port);
    void ResetCalibration();
    domain::DeviceState GetState();
    std::unique_ptr<protocol::model::SgitemData> Result();
    bool IsConnected() { return GetState().Connected; };
    void ResetCounters();
    void ResetTempCorr();
    bool IsModern();
    device::DeviceSnapshot Snapshot();
    device::ActiveProtocol Protocol() const;
    QString ProtocolName() const;
    bool IsDeprecatedProtocol() const;
    device::DeviceCapabilities Capabilities() const;
    void SetLegacyFallbackEnabled(bool enabled);

private:
    struct FreshReadState
    {
        bool hasData = false;
        bool hasLegacyRawPayload = false;
        QByteArray legacyRawPayload;
        uint8_t addr = 0;
        const IProtocolCodec* codec = nullptr;

        void Reset();
    };

    ModbusProtocol modbus;
    LegacyProtocol legacy;
    uint8_t slaveAddr = 0;
    bool autoReconnect;
    std::atomic_bool busy{false};
    std::mutex dataMutex;
    protocol::model::SgitemData data;
    bool isBusy = false;
    device::Port* port = nullptr;
    ProtocolSessionState sessionState;
    domain::DeviceOpResult lastWriteResult = domain::DeviceOpResult::Unknown;
    FreshReadState freshRead;
    LegacyWriteFlow legacyWriteFlow;
    bool legacyFallbackEnabled = true;
    ProtocolReadCycle readCycle;
    ModernProtocolCodec modernCodec;
    LegacyProtocolCodec legacyCodec;
    const IProtocolCodec* codec = &modernCodec;
    std::vector<std::unique_ptr<IProtocolHandler>> protocolHandlers;
    std::optional<uint8_t> pendingPostWriteSlaveAddr;

    bool BeginOperation();
    void EndOperation();
    std::vector<ProtocolReadCycle::Candidate> BuildReadCandidates() const;
    bool StartReadCandidate(const ProtocolReadCycle::Candidate* candidate);
    bool IsActiveReadProbeModern() const;
    bool IsActiveReadProbeLegacy() const;
    const IProtocolHandler* FindProtocolHandler(const IProtocolCodec* targetCodec) const;
    const IProtocolHandler* PrimaryProtocolHandler() const;
    const IProtocolHandler* FallbackProtocolHandler() const;
    const IProtocolHandler* CurrentProtocolHandler() const;
    const IProtocolHandler* ResolveWriteHandler() const;
    bool BeginWriteOperation();
    bool EnsureConnectedForWrite();
    bool EnsureLegacyWriteDataReady();
    void ResetFreshReadState();
    void MarkFreshRead(const IProtocolCodec* readCodec, uint8_t addr);
    void MarkModernReadSuccess();
    void MarkLegacyReadSuccess();
    QByteArray BuildLegacyPayload(std::optional<uint8_t> forcedNetAddr = std::nullopt) const;
    bool DispatchWrite(const ProtocolWriteRequest& request);
    bool DispatchConfigWrite(const writeplanner::RegisterWriteCommand& command,
                             std::optional<uint8_t> forcedNetAddr);
    void EmitWriteFailure();
    uint8_t EffectiveLegacyReadAddr() const;
    void CommitPendingPostWriteSlaveAddr();
    void ClearPendingPostWriteSlaveAddr();

private slots:
    void ModbusReadFinished();
    void ModbusWriteFinished(bool success = true);
    void ModbusConnected(bool);
    void LegacyReadFinished();
    void LegacyWriteFinished(bool success);


signals:
    void ReadFinished(bool);
    void WriteFinished(bool);
    void Connected(bool);
};
} // namespace protocol

#endif // SGITEMPROTOCOL_H


