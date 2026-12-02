#include "app/presentation/presenters/operationqueuepresenter.h"

#include <utility>

namespace app::presentation::presenters
{
bool OperationQueuePresenter::TryStart(Context& context) const
{
    const auto mode = context.workflow.mode();
    const bool canStart = mode == app::workflow::Mode::SendRequestData ||
                          mode == app::workflow::Mode::NOP;
    if (!canStart)
        return false;

    const auto queuedMode = context.queue.NextMode();
    if (!queuedMode)
        return false;

    const bool isSettingsWrite = *queuedMode == app::workflow::Mode::WriteSettings;
    if (context.settingsOnly && !isSettingsWrite)
        return false;
    if (!context.settingsOnly && isSettingsWrite)
        return false;

    app::presentation::controllers::OperationRequest request;
    if (!context.queue.TryDequeue(request))
        return false;

    if (request.mode == app::workflow::Mode::WriteCalibAll)
        context.workflow.startCalibrationBatch(std::move(*request.calibrationBatch));
    else if (!context.workflow.startOperation(request.mode, request.target))
        return false;

    context.workflow.state.uiOperationId = request.uiOperationId;
    return true;
}
} // namespace app::presentation::presenters



