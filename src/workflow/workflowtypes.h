#ifndef WORKFLOWTYPES_H
#define WORKFLOWTYPES_H

#include <array>
#include <cstdint>

namespace app::workflow
{
enum Mode
{
    SendRequestData,
    WaitResponse,
    WaitWriteOk,
    WriteSettings,
    WriteSettings2,
    WriteCalibAll,
    WriteCalib,
    WriteData,
    WriteTempData,
    VerifyData,
    ResetDevice,
    ResetAllDevices,
    ResetCalibration,
    WaitConnect,
    NOP,
    ResetCounters,
    ResetTempData
};

struct WorkflowState
{
    static constexpr int kPollingSessionCount = 32;

    int uiOperationId = 0;
    bool suppressActionResultTooltip = false;
    int writeTempCount = 0;
    int writeTempState = 0;
    bool writeTempBroadcastApplied = false;
    bool writeTempBroadcastHandled = false;
    uint32_t writeCalibState = 0;
    int writeCalibAllCount = -1;
    uint32_t writeCalibAllState = 0;
    int resetDeviceState = 0;
    int resetDeviceWaitTicks = 0;
    int resetCalibrationState = 0;
    int resetCalibrationWaitTicks = 0;
    int waitConnectTicks = 0;
    int waitConnectProbeState = 0;
    int connectProbeBudget = 0;
    int transientNoReplyBudget = 0;
    int interModernGuardTicks = 0;
    int lastSuccessfulModernPollIndex = -1;
    std::array<int, kPollingSessionCount> modernConnectedReadMisses{};
    int waitWriteOkTicks = 0;
    int settingsWritePrepRetries = 0;
};
} // namespace app::workflow

#endif // WORKFLOWTYPES_H
