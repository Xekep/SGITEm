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
    case app::workflow::Mode::WaitResponse:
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
        if (context.onPortUnavailable)
            context.onPortUnavailable();
        context.releaseExclusiveWriteWindow();
        if (context.settingsTabActive && isSettingsMode(context.workflow.mode()))
        {
            context.workflow.resetWaitConnectState();
            context.workflow.resumePolling();
        }
        context.refreshActionButtons();
        return;
    }

    app::presentation::presenters::OperationQueuePresenter::Context queueContext{
        context.workflow,
        context.operationQueue,
        true
    };
    context.operationQueuePresenter.TryStart(queueContext);

    const auto mode = context.workflow.mode();
    if (!isSettingsMode(mode) || (!context.settingsTabActive && mode != app::workflow::Mode::WriteSettings))
        return;

    const bool needsExclusiveAccess = mode == app::workflow::Mode::WaitResponse ||
                                      (mode == app::workflow::Mode::WriteSettings && !context.writeStarted);
    if (needsExclusiveAccess && !context.ensureExclusiveWriteWindow(context.sessionIndex))
    {
        context.refreshActionButtons();
        return;
    }

    context.runSettingsFlow(context.sessionIndex, context.addr);
    if (context.workflow.mode() == app::workflow::Mode::SendRequestData)
        context.releaseExclusiveWriteWindow();
}

void PollEngineController::TickRange(RangeContext& context) const
{
    if (!context.portOpen || !context.pollingTabActive || context.workflow.mode() == app::workflow::Mode::WriteSettings)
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

    if (context.workflow.mode() == app::workflow::Mode::SendRequestData &&
        !context.pollCadenceController.IsDue())
    {
        context.refreshActionButtons();
        return;
    }

    const bool pollingFlowMode =
        context.workflow.mode() == app::workflow::Mode::WaitConnect ||
        context.workflow.mode() == app::workflow::Mode::NOP ||
        context.workflow.mode() == app::workflow::Mode::SendRequestData ||
        context.workflow.mode() == app::workflow::Mode::WaitResponse;

    if (pollingFlowMode)
        context.runPollingFlow();
    else
        context.runNonPollingFlow();

    context.refreshActionButtons();
}
} // namespace app::presentation::polling


