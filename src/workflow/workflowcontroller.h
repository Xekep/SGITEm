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
    void resetWorkflowState();
    void advancePollIndex(const QVector<int>& excluded, int maxIndex = 5);
};
} // namespace app::workflow

#endif // WORKFLOWCONTROLLER_H
