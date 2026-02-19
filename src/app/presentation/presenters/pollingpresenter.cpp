#include "app/presentation/presenters/pollingpresenter.h"

namespace app::ui::presenters
{
namespace
{
constexpr int kWaitConnectGraceTicks = 3;
constexpr int kLegacyReadRetryCount = 1;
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
        if (!context.excluded.contains(context.workflow.pollIndex))
            context.onNoReply(context.workflow.pollIndex);

        context.pollingController.CompleteCycle(false);
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
        context.workflow.currentMode = app::workflow::Mode::NOP;
    }
    else
    {
        context.workflow.state.waitConnectTicks = 0;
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

    if (context.excluded.contains(context.workflow.pollIndex))
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);

    context.onBeforeSend(context.workflow.pollIndex);
    context.pollingController.BeginCycle();

    const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
    if (!context.getState(context.workflow.pollIndex).Connected)
    {
        context.workflow.state.waitConnectTicks = 0;
        context.connectDevice(context.workflow.pollIndex);
        context.onConnectIssued(absoluteAddr);
        context.workflow.currentMode = app::workflow::Mode::WaitConnect;
    }
    else
    {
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

        const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
        if (state.NoError)
        {
            context.workflow.state.waitConnectTicks = 0;
            auto data = context.getResult(context.workflow.pollIndex);
            if (data != nullptr)
            {
                cycleSuccess = true;
                const auto capabilities = context.getCapabilities(context.workflow.pollIndex);
                const bool deprecated = context.isDeprecatedProtocol(context.workflow.pollIndex);
                context.onDataSuccess(context.workflow.pollIndex, *data, capabilities, deprecated);
            }
            else
            {
                context.onNoReply(context.workflow.pollIndex);
            }
        }
        else
        {
            const bool legacyConnectedRetry =
                state.Connected &&
                context.isDeprecatedProtocol(context.workflow.pollIndex) &&
                context.workflow.state.waitConnectTicks < kLegacyReadRetryCount;

            if (legacyConnectedRetry)
            {
                ++context.workflow.state.waitConnectTicks;
                context.requestData(context.workflow.pollIndex);
                context.onRequestIssued(absoluteAddr);
                return;
            }

            context.workflow.state.waitConnectTicks = 0;
            context.onNoReply(context.workflow.pollIndex);
        }

        context.onAfterResponse(context.workflow.pollIndex);
    }

    context.pollingController.CompleteCycle(cycleSuccess);
    context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
}
} // namespace app::ui::presenters


