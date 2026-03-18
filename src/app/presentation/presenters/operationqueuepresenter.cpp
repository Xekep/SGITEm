#include "app/presentation/presenters/operationqueuepresenter.h"

namespace app::presentation::presenters
{
bool OperationQueuePresenter::TryStart(Context& context) const
{
    const auto mode = context.workflow.currentMode;
    const bool canStart = mode == app::workflow::Mode::SendRequestData ||
                          mode == app::workflow::Mode::NOP;
    if (!canStart)
        return false;

    app::presentation::controllers::OperationRequest request;
    if (!context.queue.PeekFront(request))
        return false;

    const bool isSettingsWrite = request.mode == app::workflow::Mode::WriteSettings;
    if (context.settingsOnly && !isSettingsWrite)
        return false;
    if (!context.settingsOnly && isSettingsWrite)
        return false;

    if (!context.queue.TryDequeue(request))
        return false;

    const bool requiresAddress =
        request.mode == app::workflow::Mode::ResetDevice ||
        request.mode == app::workflow::Mode::ResetCalibration ||
        request.mode == app::workflow::Mode::ResetCounters ||
        request.mode == app::workflow::Mode::ResetTempData ||
        request.mode == app::workflow::Mode::WriteCalib;
    if (requiresAddress && !request.deviceAddr.has_value())
        return false;

    if (request.deviceAddr.has_value())
        context.workflow.deviceAddr = *request.deviceAddr;
    context.workflow.state.uiOperationId = request.uiOperationId;

    if (request.mode == app::workflow::Mode::ResetDevice)
    {
        context.workflow.resetResetStates();
    }
    else if (request.mode == app::workflow::Mode::WriteTempData)
    {
        context.workflow.resetWriteTempState();
    }
    else if (request.mode == app::workflow::Mode::WriteCalib)
    {
        context.workflow.resetWriteCalibState();
    }
    else if (request.mode == app::workflow::Mode::WriteCalibAll)
    {
        context.workflow.resetWriteCalibAllState();
    }

    context.workflow.currentMode = request.mode;
    return true;
}
} // namespace app::presentation::presenters



