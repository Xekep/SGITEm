#include "workflowcontroller.h"

namespace app::workflow
{
void WorkflowController::resetWriteTempState()
{
    state.writeTempCount = 0;
    state.writeTempState = 0;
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

void WorkflowController::resetWorkflowState()
{
    resetWriteTempState();
    resetWriteCalibState();
    resetWriteCalibAllState();
    state.resetDeviceState = 0;
    state.resetDeviceWaitTicks = 0;
    state.resetCalibrationState = 0;
    state.resetCalibrationWaitTicks = 0;
    state.waitWriteOkTicks = 0;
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
} // namespace app::workflow
