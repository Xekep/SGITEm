#ifndef APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H
#define APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H

#include <optional>
#include <deque>
#include "workflow/calibrationbatch.h"
#include "workflow/workflowtypes.h"

namespace app::presentation::controllers
{
struct OperationRequest
{
    app::workflow::Mode mode = app::workflow::Mode::SendRequestData;
    app::workflow::OperationTarget target;
    int uiOperationId = 0;
    std::optional<app::workflow::CalibrationBatchRequest> calibrationBatch;
};

class OperationQueueController
{
public:
    bool Enqueue(OperationRequest request);
    std::optional<app::workflow::Mode> NextMode() const;
    bool TryDequeue(OperationRequest& request);
    bool Empty() const noexcept;
    void Remove(int uiOperationId);
    QVector<int> RemoveCalibrationBatches();
    QVector<int> TakePendingOperationIds();
    void Clear();

private:
    std::deque<OperationRequest> queue;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H



