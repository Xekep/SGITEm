#include "app/presentation/controllers/polling/pollenginecontroller.h"

namespace app::presentation::polling
{
namespace
{
bool isSettingsMode(app::workflow::Mode mode)
{
    switch (mode)
    {
    case app::workflow::Mode::WriteSettings:
    case app::workflow::Mode::WriteSettings2:
    case app::workflow::Mode::WriteData:
    case app::workflow::Mode::WaitResponse:
    case app::workflow::Mode::WaitWriteOk:
    case app::workflow::Mode::SendRequestData:
        return true;
    default:
        return false;
    }
}
}

void PollEngineController::TickSettings(SettingsContext& context) const
{
    if (!context.portOpen)
    {
        if (isSettingsMode(context.workflow.currentMode))
        {
            if (context.verifyData && context.workflow.state.uiOperationId > 0)
                context.verifyData(false);
            context.releaseExclusiveWriteWindow();
            context.workflow.state.settingsWritePrepRetries = 0;
            context.workflow.resetWaitConnectState();
            context.workflow.resetWaitWriteState();
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
        context.refreshActionButtons();
        return;
    }

    if (!context.settingsTabActive)
        return;

    app::presentation::presenters::OperationQueuePresenter::Context queueContext{
        context.workflow,
        context.operationQueue,
        true
    };
    context.operationQueuePresenter.TryStart(queueContext);

    const auto mode = context.workflow.currentMode;
    const bool settingsWriteMode =
        mode == app::workflow::Mode::WriteSettings ||
        mode == app::workflow::Mode::WriteSettings2 ||
        mode == app::workflow::Mode::WriteData ||
        mode == app::workflow::Mode::WaitResponse ||
        mode == app::workflow::Mode::WaitWriteOk;
    if (settingsWriteMode && !context.ensureExclusiveWriteWindow(context.sessionIndex))
    {
        context.refreshActionButtons();
        return;
    }

    context.runSettingsFlow(context.sessionIndex, context.addr);
    if (context.workflow.currentMode == app::workflow::Mode::SendRequestData)
        context.releaseExclusiveWriteWindow();
}

void PollEngineController::TickRange(RangeContext& context) const
{
    if (!context.portOpen || !context.pollingTabActive)
    {
        context.refreshActionButtons();
        return;
    }

    app::presentation::presenters::OperationQueuePresenter::Context queueContext{
        context.workflow,
        context.operationQueue,
        false
    };
    context.operationQueuePresenter.TryStart(queueContext);

    if (context.workflow.currentMode == app::workflow::Mode::SendRequestData &&
        !context.pollCadenceController.IsDue())
    {
        context.refreshActionButtons();
        return;
    }

    const bool pollingFlowMode =
        context.workflow.currentMode == app::workflow::Mode::WaitConnect ||
        context.workflow.currentMode == app::workflow::Mode::NOP ||
        context.workflow.currentMode == app::workflow::Mode::SendRequestData ||
        context.workflow.currentMode == app::workflow::Mode::WaitResponse;

    if (pollingFlowMode)
        context.runPollingFlow();
    else
        context.runNonPollingFlow();

    context.refreshActionButtons();
}
} // namespace app::presentation::polling


