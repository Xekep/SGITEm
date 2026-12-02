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
    sawMismatch = false;
    attempt = 0;
    graceMs = 0;
    maxAttempts = 0;
    readTimeoutMs = LegacyProtocol::kDefaultReadTimeoutMs;
}

void LegacyWriteFlow::Prepare(const ProtocolWriteRequest& request,
                              const QByteArray& baseline,
                              ModbusProtocol& modbus,
                              LegacyProtocol& legacy)
{
    Reset(legacy);
    modbus.Abort();
    legacy.Abort();
    pendingKind = request.kind;
    expectedPayload = request.payload;
    baselinePayload = baseline;
    expectedTempCorr = request.tempCorr;
}

void LegacyWriteFlow::Reset(LegacyProtocol& legacy)
{
    StopVerify(legacy);
    pendingKind = ProtocolWriteKind::RegisterWrite;
    expectedPayload.clear();
    baselinePayload.clear();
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

    if (decoded && MatchesReadback(legacy.Result()))
    {
        Reset(legacy);
        return VerifyResult::Succeeded;
    }

    verify.sawMismatch |= decoded;
    if (verify.attempt < verify.maxAttempts)
    {
        ScheduleVerifyRead(legacy, context, slaveAddr);
        return VerifyResult::RetryScheduled;
    }

    const auto result = verify.sawMismatch ? VerifyResult::Mismatch : VerifyResult::Failed;
    Reset(legacy);
    return result;
}

void LegacyWriteFlow::ConfigureVerify()
{
    verify.graceMs = kLegacyVerifyGraceMs;
    verify.maxAttempts = kLegacyVerifyMaxAttempts;
    verify.readTimeoutMs = kLegacyVerifyReadTimeoutMs;

    if (pendingKind == ProtocolWriteKind::ConfigWrite)
    {
        verify.graceMs = kLegacyWriteAllVerifyGraceMs;
        verify.maxAttempts = kLegacyWriteAllVerifyMaxAttempts;
        verify.readTimeoutMs = kLegacyWriteAllVerifyReadTimeoutMs;
    }
}

bool LegacyWriteFlow::MatchesReadback(const QByteArray& payload) const
{
    if (payload.size() != 90 && payload.size() != 91)
        return false;

    if (pendingKind == ProtocolWriteKind::TempCorrWrite)
        return static_cast<int8_t>(payload.at(65)) == expectedTempCorr;
    if (pendingKind == ProtocolWriteKind::ResetCalibrationWrite)
        return payload.mid(20, 40) == QByteArray(40, '\0');
    if (pendingKind != ProtocolWriteKind::ConfigWrite || expectedPayload.size() != 90)
        return false;

    const int valveOffset = payload.size() == 91 ? 84 : 83;
    // Compare thresholds and calibration coefficients, correction, identity and valve.
    if (payload.mid(8, 52) != expectedPayload.mid(8, 52) ||
        payload.at(65) != expectedPayload.at(65) ||
        payload.mid(78, 3) != expectedPayload.mid(78, 3) ||
        (payload.at(82) & 0x3f) != (expectedPayload.at(82) & 0x3f) ||
        (payload.at(valveOffset) != 0) != (expectedPayload.at(83) != 0))
    {
        return false;
    }

    // Resource and counters can change during normal operation. Verify them
    // when the write changed their values relative to the preceding read.
    for (int offset = 68; offset < 78; offset += 2)
    {
        const auto expected = expectedPayload.mid(offset, 2);
        if (baselinePayload.mid(offset, 2) != expected && payload.mid(offset, 2) != expected)
            return false;
    }
    return true;
}

void LegacyWriteFlow::ScheduleVerifyRead(LegacyProtocol& legacy, QObject* context, uint8_t slaveAddr)
{
    QTimer::singleShot(verify.graceMs, context, [this, &legacy, slaveAddr, generation = verifyGeneration]()
    {
        if (!verify.pending || generation != verifyGeneration)
            return;

        ++verify.attempt;
        legacy.ReadAllData(slaveAddr);
    });
}

void LegacyWriteFlow::StopVerify(LegacyProtocol& legacy)
{
    ++verifyGeneration;
    if (verify.readTimeoutOverridden)
    {
        legacy.SetReadTimeout(LegacyProtocol::kDefaultReadTimeoutMs);
        verify.readTimeoutOverridden = false;
    }
    verify.Reset();
}
} // namespace protocol
