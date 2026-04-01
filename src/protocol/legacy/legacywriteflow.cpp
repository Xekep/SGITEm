#include "protocol/legacy/legacywriteflow.h"

#include <QTimer>
#include "protocol/modern/modbusprotocol.h"

namespace protocol
{
namespace
{
constexpr int kLegacyVerifyGraceMs = 120;
constexpr int kLegacyVerifyMaxAttempts = 4;
constexpr uint kLegacyVerifyReadTimeoutMs = 300;
constexpr int kLegacyWriteAllVerifyGraceMs = 500;
constexpr int kLegacyWriteAllVerifyMaxAttempts = 10;
constexpr uint kLegacyWriteAllVerifyReadTimeoutMs = 500;
}

void LegacyWriteFlow::VerifyState::Reset()
{
    pending = false;
    attempt = 0;
    graceMs = 0;
    maxAttempts = 0;
    readTimeoutMs = LegacyProtocol::kDefaultReadTimeoutMs;
}

void LegacyWriteFlow::Prepare(Operation op, ModbusProtocol& modbus, LegacyProtocol& legacy)
{
    Reset(legacy);
    modbus.Abort();
    legacy.Abort();
    pendingOperation = op;
}

void LegacyWriteFlow::Reset(LegacyProtocol& legacy)
{
    StopVerify(legacy);
    pendingOperation = Operation::None;
}

bool LegacyWriteFlow::VerifyPending() const
{
    return verify.pending;
}

void LegacyWriteFlow::StartVerify(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr)
{
    ConfigureVerify();
    verify.pending = true;
    verify.attempt = 0;
    if (!verify.readTimeoutOverridden)
    {
        legacy.SetReadTimeout(verify.readTimeoutMs);
        verify.readTimeoutOverridden = true;
    }
    ScheduleVerifyRead(legacy, context, slaveAddr);
}

LegacyWriteFlow::VerifyResult LegacyWriteFlow::HandleVerifyReadResult(bool decoded,
                                                                      LegacyProtocol& legacy,
                                                                      QObject* context,
                                                                      uint8_t slaveAddr)
{
    if (!verify.pending)
        return VerifyResult::NotActive;

    if (decoded)
    {
        Reset(legacy);
        return VerifyResult::Succeeded;
    }

    if (verify.attempt < verify.maxAttempts)
    {
        ScheduleVerifyRead(legacy, context, slaveAddr);
        return VerifyResult::RetryScheduled;
    }

    Reset(legacy);
    return VerifyResult::Failed;
}

void LegacyWriteFlow::ConfigureVerify()
{
    verify.graceMs = kLegacyVerifyGraceMs;
    verify.maxAttempts = kLegacyVerifyMaxAttempts;
    verify.readTimeoutMs = kLegacyVerifyReadTimeoutMs;

    if (pendingOperation == Operation::WriteAllData)
    {
        verify.graceMs = kLegacyWriteAllVerifyGraceMs;
        verify.maxAttempts = kLegacyWriteAllVerifyMaxAttempts;
        verify.readTimeoutMs = kLegacyWriteAllVerifyReadTimeoutMs;
    }
}

void LegacyWriteFlow::ScheduleVerifyRead(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr)
{
    QTimer::singleShot(verify.graceMs, context, [this, &legacy, slaveAddr]()
    {
        if (!verify.pending)
            return;

        ++verify.attempt;
        legacy.ReadAllData(slaveAddr);
    });
}

void LegacyWriteFlow::StopVerify(LegacyProtocol& legacy)
{
    if (verify.readTimeoutOverridden)
    {
        legacy.SetReadTimeout(LegacyProtocol::kDefaultReadTimeoutMs);
        verify.readTimeoutOverridden = false;
    }
    verify.Reset();
}
} // namespace protocol
