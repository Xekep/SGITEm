#ifndef LEGACYWRITEFLOW_H
#define LEGACYWRITEFLOW_H

#include <QObject>
#include "protocol/legacy/legacyprotocol.h"

namespace protocol
{
class ModbusProtocol;

class LegacyWriteFlow
{
public:
    enum class Operation
    {
        None,
        WriteAllData,
        ResetCalibration,
        TempCorr
    };

    enum class VerifyResult
    {
        NotActive,
        RetryScheduled,
        Succeeded,
        Failed
    };

    void Prepare(Operation op, ModbusProtocol& modbus, LegacyProtocol& legacy);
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
        int graceMs = 0;
        int maxAttempts = 0;
        uint readTimeoutMs = LegacyProtocol::kDefaultReadTimeoutMs;

        void Reset();
    };

    void ConfigureVerify();
    void ScheduleVerifyRead(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr);
    void StopVerify(LegacyProtocol& legacy);

    VerifyState verify;
    Operation pendingOperation = Operation::None;
};
} // namespace protocol

#endif // LEGACYWRITEFLOW_H
