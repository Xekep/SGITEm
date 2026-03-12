#include "app/presentation/presenters/pollingpresenter.h"

namespace app::ui::presenters
{
namespace
{
// Keep enough time for protocol carousel connect (modern->legacy fallback)
// to settle, but keep strict no-reply behavior after a data request.
constexpr int kWaitConnectGraceTicks = 8;

void dispatchNoReply(PollingPresenter::Context& context, int index)
{
    context.onNoReply(index);
}

bool consumeWarmupBudget(int& budget)
{
    if (budget <= 0)
        return false;

    --budget;
    return true;
}
}

bool PollingPresenter::Tick(Context& context) const
{
    if (context.workflow.currentMode == app::workflow::Mode::WaitConnect)
        HandleWaitConnect(context);

    if (context.workflow.currentMode == app::workflow::Mode::NOP)
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;

    if (context.workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        HandleSendRequestData(context);
        return true;
    }

    if (context.workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        HandleWaitResponse(context);
        return true;
    }

    return context.workflow.currentMode == app::workflow::Mode::WaitConnect;
}

void PollingPresenter::HandleWaitConnect(Context& context) const
{
    const auto state = context.getState(context.workflow.pollIndex);
    if (state.Busy)
    {
        context.onBusy();
        return;
    }

    if (!state.Connected)
    {
        ++context.workflow.state.waitConnectTicks;
        if (context.workflow.state.waitConnectTicks < kWaitConnectGraceTicks)
            return;

        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        const bool suppressTransientNoReply = consumeWarmupBudget(context.workflow.state.connectProbeBudget);
        if (!context.excluded.contains(context.workflow.pollIndex))
        {
            if (suppressTransientNoReply)
            {
                if (context.onTransientNoReply)
                    context.onTransientNoReply(context.workflow.pollIndex);
            }
            else
            {
                dispatchNoReply(context, context.workflow.pollIndex);
            }
        }

        context.pollingController.CompleteCycle(false);
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
        context.workflow.currentMode = app::workflow::Mode::NOP;
    }
    else
    {
        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        consumeWarmupBudget(context.workflow.state.connectProbeBudget);
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
}

void PollingPresenter::HandleSendRequestData(Context& context) const
{
    int excludedInRange = 0;
    for (int i = 0; i < context.activeDeviceCount; ++i)
    {
        if (context.excluded.contains(i))
            ++excludedInRange;
    }

    if (excludedInRange == context.activeDeviceCount)
    {
        context.onAllExcluded();
        context.pollingController.CompleteCycle(false);
        return;
    }

    int guard = 0;
    while (guard++ <= context.activeMaxIndex + 1 &&
           context.excluded.contains(context.workflow.pollIndex))
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);

    guard = 0;
    while (guard++ <= context.activeMaxIndex + 1 &&
           context.shouldDeferPoll &&
           context.shouldDeferPoll(context.workflow.pollIndex))
    {
        if (context.onPollDeferred)
            context.onPollDeferred(context.workflow.pollIndex);
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
    }

    context.onBeforeSend(context.workflow.pollIndex);
    context.pollingController.BeginCycle();

    const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
    if (!context.getState(context.workflow.pollIndex).Connected)
    {
        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        context.connectDevice(context.workflow.pollIndex);
        context.onConnectIssued(absoluteAddr);
        context.workflow.currentMode = app::workflow::Mode::WaitConnect;
    }
    else
    {
        context.workflow.state.waitConnectProbeState = 0;
        context.requestData(context.workflow.pollIndex);
        context.onRequestIssued(absoluteAddr);
        context.workflow.currentMode = app::workflow::Mode::WaitResponse;
    }
}

void PollingPresenter::HandleWaitResponse(Context& context) const
{
    bool cycleSuccess = false;

    if (!context.excluded.contains(context.workflow.pollIndex))
    {
        const auto state = context.getState(context.workflow.pollIndex);
        if (state.Busy)
        {
            context.onBusy();
            return;
        }

        if (state.NoError)
        {
            context.workflow.state.waitConnectTicks = 0;
            auto data = context.getResult(context.workflow.pollIndex);
            if (data != nullptr)
            {
                cycleSuccess = true;
                consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
                const auto capabilities = context.getCapabilities(context.workflow.pollIndex);
                const bool deprecated = context.isDeprecatedProtocol(context.workflow.pollIndex);
                context.onDataSuccess(context.workflow.pollIndex, *data, capabilities, deprecated);
            }
            else
            {
                const bool suppressTransientNoReply =
                    consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
                if (suppressTransientNoReply)
                {
                    if (context.onTransientNoReply)
                        context.onTransientNoReply(context.workflow.pollIndex);
                }
                else
                {
                    dispatchNoReply(context, context.workflow.pollIndex);
                }
            }
        }
        else
        {
            context.workflow.state.waitConnectTicks = 0;
            const bool suppressTransientNoReply =
                consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
            if (suppressTransientNoReply)
            {
                if (context.onTransientNoReply)
                    context.onTransientNoReply(context.workflow.pollIndex);
            }
            else
            {
                dispatchNoReply(context, context.workflow.pollIndex);
            }
        }

        context.onAfterResponse(context.workflow.pollIndex);
    }

    context.pollingController.CompleteCycle(cycleSuccess);
    context.workflow.state.waitConnectProbeState = 0;
    context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
}
} // namespace app::ui::presenters


