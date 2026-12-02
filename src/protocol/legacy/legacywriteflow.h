#ifndef LEGACYWRITEFLOW_H
#define LEGACYWRITEFLOW_H

#include <QObject>
#include "protocol/legacy/legacyprotocol.h"
#include "protocol/protocolhandler.h"

namespace protocol
{
class ModbusProtocol;

class LegacyWriteFlow
{
public:
    enum class VerifyResult
    {
        NotActive,
        RetryScheduled,
        Succeeded,
        Failed,
        Mismatch
    };

    void Prepare(const ProtocolWriteRequest& request,
                 const QByteArray& baseline,
                 ModbusProtocol& modbus,
                 LegacyProtocol& legacy);
    void Reset(LegacyProtocol& legacy);
    bool VerifyPending() const;
    void StartVerify(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr);
    VerifyResult HandleVerifyReadResult(bool decoded,
                                        LegacyProtocol& legacy,
                                        QObject* context,
                                        uint8_t slaveAddr);

private:
    struct VerifyState
    {
        bool pending = false;
        int attempt = 0;
        bool readTimeoutOverridden = false;
        bool sawMismatch = false;
        int graceMs = 0;
        int maxAttempts = 0;
        uint readTimeoutMs = LegacyProtocol::kDefaultReadTimeoutMs;

        void Reset();
    };

    void ConfigureVerify();
    bool MatchesReadback(const QByteArray& payload) const;
    void ScheduleVerifyRead(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr);
    void StopVerify(LegacyProtocol& legacy);

    VerifyState verify;
    ProtocolWriteKind pendingKind = ProtocolWriteKind::RegisterWrite;
    QByteArray expectedPayload;
    QByteArray baselinePayload;
    int8_t expectedTempCorr = 0;
    uint64_t verifyGeneration = 0;
};
} // namespace protocol

#endif // LEGACYWRITEFLOW_H
