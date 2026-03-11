#ifndef WORKFLOWCONTROLLER_H
#define WORKFLOWCONTROLLER_H

#include <cstdint>
#include <QVector>
#include "workflowtypes.h"

namespace app::workflow
{
class WorkflowController
{
public:
    Mode currentMode = Mode::SendRequestData;
    uint32_t deviceAddr = 0;
    int pollIndex = 0;
    WorkflowState state;

    void resetWriteTempState();
    void resetWriteCalibState();
    void resetWriteCalibAllState();
    void resetWaitConnectState();
    void resetResetStates();
    void resetWaitWriteState();
    void primePollingWarmupBudgets(int activeDeviceCount,
                                   int transientMultiplier = 2,
                                   int transientBudgetCap = 6,
                                   int probeMultiplier = 2,
                                   int probeBudgetCap = 6);
    void resetWorkflowState();
    void advancePollIndex(const QVector<int>& excluded, int maxIndex);
    void normalizePollIndex(int maxIndex);
    void resumePolling();
    void resumePollingFromStart();
};
} // namespace app::workflow

#endif // WORKFLOWCONTROLLER_H
