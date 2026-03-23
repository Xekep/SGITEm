#ifndef APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H
#define APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H

#include <optional>

#include <QString>
#include <QVector>
#include <QWidget>

#include "app/features/operationlaunchfeature.h"
#include "app/features/rangewritefeature.h"
#include "app/presentation/presenters/resetpresenter.h"
#include "app/presentation/presenters/writeoperationspresenter.h"

namespace app::orchestration
{
class CalibrationOrchestrator;
}

namespace app::presentation::controllers
{
class OperationQueueController;
}

namespace app::orchestration
{
class OperationOrchestrator
{
public:
    app::presentation::presenters::ResetPresenter& ResetPresenter() { return resetPresenter_; }

    int AllocateOperationId();

    void Enqueue(app::presentation::controllers::OperationQueueController& queue,
                 app::workflow::Mode mode,
                 std::optional<uint32_t> deviceAddr,
                 int uiOperationId);

    int EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                       app::workflow::Mode mode,
                       std::optional<uint32_t> deviceAddr,
                       QWidget* parent);

    int EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                        app::workflow::Mode mode,
                        std::optional<uint32_t> deviceAddr,
                        const QString& title,
                        int total,
                        QWidget* parent);

    void ShowLoading(int uiOperationId, QWidget* parent);

    void ResetRangeWriteBatchState(app::workflow::WorkflowController& workflow);
    QVector<int>& CalibrationTargetRows();

    void TickRangeWrite(app::features::RangeWriteFeature::Context& context,
                        app::orchestration::CalibrationOrchestrator& calibrationOrchestrator);

private:
    app::features::OperationLaunchFeature operationLaunchFeature_;
    app::features::RangeWriteFeature rangeWriteFeature_;
    app::presentation::presenters::WriteOperationsPresenter writeOperationsPresenter_;
    app::presentation::presenters::ResetPresenter resetPresenter_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H
