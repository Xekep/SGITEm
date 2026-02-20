#ifndef SGITEMPROTOCOL_H
#define SGITEMPROTOCOL_H

#include <QObject>
#include <atomic>
#include <mutex>
#include <memory>
#include <array>
#include <functional>
#include "protocol/modbusprotocol.h"
#include "protocol/legacyprotocol.h"
#include "protocol/protocolcodec.h"
#include "protocol/protocolprobechain.h"
#include "domain/sgitem.h"

namespace protocol
{
class SgitemProtocol : public domain::Sgitem
{
    Q_OBJECT
public:
    ~SgitemProtocol();
    bool OpenProtocol(device::Port* port, bool autoReconnect = true);
    bool IsOpen() { return modbus.IsOpen(); };
    void CloseProtocol();
    void GetData();
    void SendData(const domain::SgitemData& data);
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
    std::unique_ptr<domain::SgitemData> Result();
    bool IsConnected() override { return GetState().Connected; };
    void ResetCounters();
    void ResetTempCorr();
    bool IsModern() override;
    QString ProtocolName() const;
    bool IsDeprecatedProtocol() const;
    void SetLegacyFallbackEnabled(bool enabled);

private:
    struct ReadProbe
    {
        const IProtocolCodec* codec = nullptr;
        bool deprecated = false;
        void (SgitemProtocol::*startRead)() = nullptr;
    };

    ModbusProtocol modbus;
    LegacyProtocol legacy;
    uint8_t slaveAddr = 0;
    bool autoReconnect;
    std::atomic_bool busy{false};
    std::mutex dataMutex;
    domain::SgitemData data;
    bool isBusy = false;
    device::Port* port = nullptr;
    bool _notconnected = false;
    bool modernRequested = true;
    bool modernConnected = false;
    bool legacyConnected = false;
    bool connectInProgress = false;
    bool legacyProbeInProgress = false;
    bool readInProgress = false;
    bool legacyFallbackEnabled = true;
    std::array<ReadProbe, 4> readProbeOrder{};
    int readProbeCount = 0;
    int readProbeIndex = -1;
    ModernProtocolCodec modernCodec;
    LegacyProtocolCodec legacyCodec;
    const IProtocolCodec* codec = &modernCodec;
    ProtocolProbeChain probeChain;

    bool BeginOperation();
    void EndOperation();
    void StartReadModern();
    void StartReadLegacy();
    void BuildReadProbeOrder();
    bool StartReadProbeAt(int index);
    bool StartNextReadProbe();
    bool IsActiveReadProbeModern() const;
    bool IsActiveReadProbeLegacy() const;
    bool RequiresModernForWrite();
    QByteArray BuildLegacyPayload() const;
    void EmitWriteFailure();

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


