#include "workflowcontroller.h"
#include <algorithm>

namespace app::workflow
{
void WorkflowController::resetWriteTempState()
{
    state.writeTempCount = 0;
    state.writeTempState = 0;
    state.writeTempBroadcastApplied = false;
    state.writeTempBroadcastHandled = false;
}

void WorkflowController::resetWriteCalibState()
{
    state.writeCalibState = 0;
}

void WorkflowController::resetWriteCalibAllState()
{
    state.writeCalibAllCount = -1;
    state.writeCalibAllState = 0;
}

void WorkflowController::resetWaitConnectState()
{
    state.waitConnectTicks = 0;
    state.waitConnectProbeState = 0;
}

void WorkflowController::resetResetStates()
{
    state.resetDeviceState = 0;
    state.resetDeviceWaitTicks = 0;
    state.resetCalibrationState = 0;
    state.resetCalibrationWaitTicks = 0;
}

void WorkflowController::resetWaitWriteState()
{
    state.waitWriteOkTicks = 0;
}

void WorkflowController::primePollingWarmupBudgets(int activeDeviceCount,
                                                   int transientMultiplier,
                                                   int transientBudgetCap,
                                                   int probeMultiplier,
                                                   int probeBudgetCap)
{
    const int active = std::max(1, activeDeviceCount);
    const int rawTransientBudget = std::max(1, active * transientMultiplier);
    state.transientNoReplyBudget = std::max(1, std::min(rawTransientBudget, transientBudgetCap));
    const int rawProbeBudget = std::max(1, active * probeMultiplier);
    state.connectProbeBudget = std::max(1, std::min(rawProbeBudget, probeBudgetCap));
}

void WorkflowController::resetWorkflowState()
{
    state.uiOperationId = 0;
    state.suppressActionResultTooltip = false;
    resetWriteTempState();
    resetWriteCalibState();
    resetWriteCalibAllState();
    resetResetStates();
    resetWaitWriteState();
    resetWaitConnectState();
    state.connectProbeBudget = 0;
    state.transientNoReplyBudget = 0;
    state.interModernGuardTicks = 0;
    state.lastSuccessfulModernPollIndex = -1;
    state.modernConnectedReadMisses.fill(0);
}

void WorkflowController::advancePollIndex(const QVector<int>& excluded, int maxIndex)
{
    for (int i = 0; i <= maxIndex; ++i)
    {
        ++pollIndex;
        if (pollIndex > maxIndex || pollIndex < 0)
            pollIndex = 0;
        if (!excluded.contains(pollIndex))
            break;
    }
}

void WorkflowController::normalizePollIndex(int maxIndex)
{
    if (pollIndex < 0 || pollIndex > maxIndex)
        pollIndex = 0;
}

void WorkflowController::resumePolling()
{
    currentMode = Mode::SendRequestData;
}

void WorkflowController::resumePollingFromStart()
{
    resumePolling();
    pollIndex = 0;
}
} // namespace app::workflow
