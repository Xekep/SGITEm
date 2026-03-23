#include "app/orchestration/operationorchestrator.h"

#include "app/orchestration/calibrationorchestrator.h"
#include "app/presentation/controllers/operationqueuecontroller.h"

namespace app::orchestration
{
int OperationOrchestrator::AllocateOperationId()
{
    return operationLaunchFeature_.AllocateOperationId();
}

void OperationOrchestrator::Enqueue(app::presentation::controllers::OperationQueueController& queue,
                                    app::workflow::Mode mode,
                                    std::optional<uint32_t> deviceAddr,
                                    int uiOperationId)
{
    operationLaunchFeature_.Enqueue(queue, mode, deviceAddr, uiOperationId);
}

int OperationOrchestrator::EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                                          app::workflow::Mode mode,
                                          std::optional<uint32_t> deviceAddr,
                                          QWidget* parent)
{
    return operationLaunchFeature_.EnqueueLoading(queue, mode, deviceAddr, parent);
}

int OperationOrchestrator::EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                                           app::workflow::Mode mode,
                                           std::optional<uint32_t> deviceAddr,
                                           const QString& title,
                                           int total,
                                           QWidget* parent)
{
    return operationLaunchFeature_.EnqueueProgress(queue, mode, deviceAddr, title, total, parent);
}

void OperationOrchestrator::ShowLoading(int uiOperationId, QWidget* parent)
{
    operationLaunchFeature_.ShowLoading(uiOperationId, parent);
}

void OperationOrchestrator::ResetRangeWriteBatchState(app::workflow::WorkflowController& workflow)
{
    rangeWriteFeature_.ResetBatchState(workflow);
}

QVector<int>& OperationOrchestrator::CalibrationTargetRows()
{
    return rangeWriteFeature_.CalibrationTargetRows();
}

void OperationOrchestrator::TickRangeWrite(app::features::RangeWriteFeature::Context& context,
                                           app::orchestration::CalibrationOrchestrator& calibrationOrchestrator)
{
    rangeWriteFeature_.Tick(
        context,
        writeOperationsPresenter_,
        calibrationOrchestrator.WritePresenter(),
        resetPresenter_);
}
} // namespace app::orchestration
