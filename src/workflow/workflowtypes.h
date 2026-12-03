#ifndef WORKFLOWTYPES_H
#define WORKFLOWTYPES_H

#include <array>
#include <variant>

#include "domain/sensordiscovery.h"

namespace app::workflow
{
enum Mode
{
    SendRequestData,
    WaitResponse,
    WaitWriteOk,
    WriteSettings,
    WriteCalibAll,
    WriteCalib,
    WriteTempData,
    VerifyData,
    ResetDevice,
    ResetCalibration,
    WaitConnect,
    NOP,
    ResetCounters,
    ResetTempData
};

struct DeviceAddress
{
    int value;

    bool isValid() const { return value >= 1 && value <= 247; }
};

struct SessionIndex
{
    int value;
};

struct RangeSessionTarget
{
    SessionIndex index;
    DeviceAddress address;

    bool matchesRange(int baseAddress, int sessionCount) const
    {
        return address.isValid() && baseAddress > 0 && index.value >= 0 &&
               index.value < sessionCount && index.value == address.value - baseAddress;
    }
};

using OperationTarget = std::variant<std::monostate, DeviceAddress, RangeSessionTarget>;

inline bool acceptsOperationTarget(Mode mode, const OperationTarget& target)
{
    switch (mode)
    {
    case Mode::ResetDevice:
        if (const auto* address = std::get_if<DeviceAddress>(&target))
            return address->isValid();
        return false;
    case Mode::WriteCalib:
    case Mode::ResetCalibration:
    case Mode::ResetCounters:
    case Mode::ResetTempData:
        if (const auto* session = std::get_if<RangeSessionTarget>(&target))
            return session->index.value >= 0 && session->address.isValid();
        return false;
    case Mode::WriteSettings:
    case Mode::WriteTempData:
    case Mode::WriteCalibAll:
        return std::holds_alternative<std::monostate>(target);
    default:
        return false;
    }
}

struct WorkflowState
{
    static constexpr int kPollingSessionCount = domain::sensor_discovery::kLastAddress;

    int uiOperationId = 0;
    bool suppressActionResultTooltip = false;
    int waitConnectTicks = 0;
    int waitConnectProbeState = 0;
    int connectProbeBudget = 0;
    int transientNoReplyBudget = 0;
    int interModernGuardTicks = 0;
    int lastSuccessfulModernPollIndex = -1;
    std::array<int, kPollingSessionCount> modernConnectedReadMisses{};
};
} // namespace app::workflow

#endif // WORKFLOWTYPES_H
