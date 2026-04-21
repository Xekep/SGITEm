#include "app/presentation/presenters/polling/pollpresenter.h"
#include "utils/tracelogger.h"

namespace app::presentation::polling
{
namespace
{
// Keep enough time for protocol carousel connect (modern->legacy fallback)
// to settle, but keep strict no-reply behavior after a data request.
constexpr int kWaitConnectGraceTicks = 8;
constexpr int kInterModernGuardTicks = 1;
constexpr int kModernReconnectAfterMisses = 2;

void dispatchNoReply(PollPresenter::Context& context, int index)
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

bool isModernRow(const PollPresenter::Context& context, int row)
{
    return !(context.isDeprecatedProtocol && context.isDeprecatedProtocol(row));
}

bool hasModernMissSlot(int row)
{
    return row >= 0 && row < app::workflow::WorkflowState::kPollingSessionCount;
}

void resetModernMissCount(app::workflow::WorkflowController& workflow, int row)
{
    if (hasModernMissSlot(row))
        workflow.state.modernConnectedReadMisses[static_cast<size_t>(row)] = 0;
}

int modernMissCount(const app::workflow::WorkflowController& workflow, int row)
{
    if (!hasModernMissSlot(row))
        return 0;
    return workflow.state.modernConnectedReadMisses[static_cast<size_t>(row)];
}

int bumpModernMissCount(app::workflow::WorkflowController& workflow, int row)
{
    if (!hasModernMissSlot(row))
        return 0;

    int& count = workflow.state.modernConnectedReadMisses[static_cast<size_t>(row)];
    ++count;
    return count;
}

void tracePolling(const QString& line)
{
    utils::TraceLogger::Write("polling", line);
}
}

bool PollPresenter::Tick(Context& context) const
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

void PollPresenter::HandleWaitConnect(Context& context) const
{
    const auto state = context.getState(context.workflow.pollIndex);
    const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
    const bool staleRow =
        context.isStaleRow && context.isStaleRow(context.workflow.pollIndex);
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

        tracePolling(QString("wait-connect-timeout row=%1 addr=%2 stale=%3 probeState=%4")
                         .arg(context.workflow.pollIndex)
                         .arg(absoluteAddr)
                         .arg(staleRow)
                         .arg(context.workflow.state.waitConnectProbeState));

        context.workflow.state.waitConnectTicks = 0;
        const bool shouldFollowupReadProbe =
            context.workflow.state.waitConnectProbeState == 0 &&
            (staleRow || context.legacyFallbackEnabled);
        if (shouldFollowupReadProbe)
        {
            context.workflow.state.waitConnectProbeState = 1;
            context.requestData(context.workflow.pollIndex);
            context.onRequestIssued(absoluteAddr);
            tracePolling(QString("wait-connect-followup-read row=%1 addr=%2 stale=%3 legacyFallback=%4")
                             .arg(context.workflow.pollIndex)
                             .arg(absoluteAddr)
                             .arg(staleRow)
                             .arg(context.legacyFallbackEnabled));
            context.workflow.currentMode = app::workflow::Mode::WaitResponse;
            return;
        }

        context.workflow.state.waitConnectProbeState = 0;
        const bool suppressTransientNoReply = consumeWarmupBudget(context.workflow.state.connectProbeBudget);
        if (!context.excluded.contains(context.workflow.pollIndex))
        {
            if (suppressTransientNoReply)
            {
                if (!staleRow && context.onTransientNoReply)
                    context.onTransientNoReply(context.workflow.pollIndex);
            }
            else
            {
                tracePolling(QString("wait-connect-final-noreply row=%1 addr=%2")
                                 .arg(context.workflow.pollIndex)
                                 .arg(absoluteAddr));
                dispatchNoReply(context, context.workflow.pollIndex);
            }
        }

        context.pollCadenceController.CompleteCycle(false);
        context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
        context.workflow.currentMode = app::workflow::Mode::NOP;
    }
    else
    {
        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        resetModernMissCount(context.workflow, context.workflow.pollIndex);
        consumeWarmupBudget(context.workflow.state.connectProbeBudget);
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
}

void PollPresenter::HandleSendRequestData(Context& context) const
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
        context.pollCadenceController.CompleteCycle(false);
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
    context.pollCadenceController.BeginCycle();

    const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
    const auto state = context.getState(context.workflow.pollIndex);
    const bool staleRow =
        context.isStaleRow && context.isStaleRow(context.workflow.pollIndex);
    const bool currentRowModern = isModernRow(context, context.workflow.pollIndex);
    const bool lastSuccessfulModernIsDifferent =
        context.workflow.state.lastSuccessfulModernPollIndex >= 0 &&
        context.workflow.state.lastSuccessfulModernPollIndex != context.workflow.pollIndex;
    const int modernMisses = modernMissCount(context.workflow, context.workflow.pollIndex);
    if (currentRowModern &&
        lastSuccessfulModernIsDifferent &&
        context.workflow.state.interModernGuardTicks > 0)
    {
        --context.workflow.state.interModernGuardTicks;
        tracePolling(QString("send-deferred row=%1 addr=%2 reason=inter-modern-guard remaining=%3")
                         .arg(context.workflow.pollIndex)
                         .arg(absoluteAddr)
                         .arg(context.workflow.state.interModernGuardTicks));
        return;
    }

    if (currentRowModern && state.Connected && modernMisses >= kModernReconnectAfterMisses)
    {
        resetModernMissCount(context.workflow, context.workflow.pollIndex);
        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        context.connectDevice(context.workflow.pollIndex);
        context.onConnectIssued(absoluteAddr);
        tracePolling(QString("send row=%1 addr=%2 stale=%3 action=reconnect-after-misses misses=%4")
                         .arg(context.workflow.pollIndex)
                         .arg(absoluteAddr)
                         .arg(staleRow)
                         .arg(modernMisses));
        context.workflow.currentMode = app::workflow::Mode::WaitConnect;
        return;
    }

    const bool legacyPreferred =
        staleRow && context.isDeprecatedProtocol &&
        context.isDeprecatedProtocol(context.workflow.pollIndex);

    if (staleRow && !legacyPreferred && !state.Connected)
    {
        context.workflow.state.waitConnectTicks = 0;
        context.workflow.state.waitConnectProbeState = 0;
        context.connectDevice(context.workflow.pollIndex);
        context.onConnectIssued(absoluteAddr);
        tracePolling(QString("send row=%1 addr=%2 stale=%3 action=force-connect-modern")
                         .arg(context.workflow.pollIndex)
                         .arg(absoluteAddr)
                         .arg(staleRow));
        context.workflow.currentMode = app::workflow::Mode::WaitConnect;
    }
    else if (!state.Connected)
    {
        if (legacyPreferred)
        {
            context.workflow.state.waitConnectTicks = 0;
            context.workflow.state.waitConnectProbeState = 0;
            context.requestData(context.workflow.pollIndex);
            context.onRequestIssued(absoluteAddr);
            tracePolling(QString("send row=%1 addr=%2 stale=%3 action=direct-read legacyPreferred=1")
                             .arg(context.workflow.pollIndex)
                             .arg(absoluteAddr)
                             .arg(staleRow));
            context.workflow.currentMode = app::workflow::Mode::WaitResponse;
        }
        else
        {
            context.workflow.state.waitConnectTicks = 0;
            context.workflow.state.waitConnectProbeState = 0;
            context.connectDevice(context.workflow.pollIndex);
            context.onConnectIssued(absoluteAddr);
            tracePolling(QString("send row=%1 addr=%2 stale=%3 action=connect legacyPreferred=0")
                             .arg(context.workflow.pollIndex)
                             .arg(absoluteAddr)
                             .arg(staleRow));
            context.workflow.currentMode = app::workflow::Mode::WaitConnect;
        }
    }
    else
    {
        context.workflow.state.waitConnectProbeState = 0;
        context.requestData(context.workflow.pollIndex);
        context.onRequestIssued(absoluteAddr);
        tracePolling(QString("send row=%1 addr=%2 stale=%3 action=read connected=1")
                         .arg(context.workflow.pollIndex)
                         .arg(absoluteAddr)
                         .arg(context.isStaleRow && context.isStaleRow(context.workflow.pollIndex)));
        context.workflow.currentMode = app::workflow::Mode::WaitResponse;
    }
}

void PollPresenter::HandleWaitResponse(Context& context) const
{
    bool cycleSuccess = false;
    const int absoluteAddr = context.baseAddr + context.workflow.pollIndex;
    const bool staleRow =
        context.isStaleRow && context.isStaleRow(context.workflow.pollIndex);

    if (!context.excluded.contains(context.workflow.pollIndex))
    {
        const auto state = context.getState(context.workflow.pollIndex);
        const bool connectedModern = isModernRow(context, context.workflow.pollIndex) && state.Connected;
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
                resetModernMissCount(context.workflow, context.workflow.pollIndex);
                consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
                const auto capabilities = context.getCapabilities(context.workflow.pollIndex);
                const bool deprecated = context.isDeprecatedProtocol(context.workflow.pollIndex);
                if (!deprecated)
                {
                    context.workflow.state.lastSuccessfulModernPollIndex = context.workflow.pollIndex;
                    context.workflow.state.interModernGuardTicks = kInterModernGuardTicks;
                }
                tracePolling(QString("wait-response-success row=%1 addr=%2 stale=%3 deprecated=%4")
                                 .arg(context.workflow.pollIndex)
                                 .arg(absoluteAddr)
                                 .arg(staleRow)
                                 .arg(deprecated));
                context.onDataSuccess(context.workflow.pollIndex, *data, capabilities, deprecated);
            }
            else
            {
                if (staleRow && context.workflow.state.waitConnectProbeState == 0)
                {
                    context.workflow.state.waitConnectProbeState = 1;
                    context.requestData(context.workflow.pollIndex);
                    context.onRequestIssued(absoluteAddr);
                    tracePolling(QString("wait-response-retry-null row=%1 addr=%2")
                                     .arg(context.workflow.pollIndex)
                                     .arg(absoluteAddr));
                    return;
                }

                const int missCount = connectedModern
                    ? bumpModernMissCount(context.workflow, context.workflow.pollIndex)
                    : 0;
                const bool suppressTransientNoReply =
                    consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
                if (suppressTransientNoReply)
                {
                    if (context.onTransientNoReply)
                        context.onTransientNoReply(context.workflow.pollIndex);
                }
                else
                {
                    tracePolling(QString("wait-response-final-noreply-null row=%1 addr=%2 modernMisses=%3")
                                     .arg(context.workflow.pollIndex)
                                     .arg(absoluteAddr)
                                     .arg(missCount));
                    dispatchNoReply(context, context.workflow.pollIndex);
                }
            }
        }
        else
        {
            context.workflow.state.waitConnectTicks = 0;
            if (staleRow && context.workflow.state.waitConnectProbeState == 0)
            {
                context.workflow.state.waitConnectProbeState = 1;
                context.requestData(context.workflow.pollIndex);
                context.onRequestIssued(absoluteAddr);
                tracePolling(QString("wait-response-retry-error row=%1 addr=%2")
                                 .arg(context.workflow.pollIndex)
                                 .arg(absoluteAddr));
                return;
            }

            const int missCount = connectedModern
                ? bumpModernMissCount(context.workflow, context.workflow.pollIndex)
                : 0;
            const bool suppressTransientNoReply =
                consumeWarmupBudget(context.workflow.state.transientNoReplyBudget);
            if (suppressTransientNoReply)
            {
                if (context.onTransientNoReply)
                    context.onTransientNoReply(context.workflow.pollIndex);
            }
            else
            {
                tracePolling(QString("wait-response-final-noreply-error row=%1 addr=%2 modernMisses=%3")
                                 .arg(context.workflow.pollIndex)
                                 .arg(absoluteAddr)
                                 .arg(missCount));
                dispatchNoReply(context, context.workflow.pollIndex);
            }
        }

        context.onAfterResponse(context.workflow.pollIndex);
    }

    context.pollCadenceController.CompleteCycle(cycleSuccess);
    context.workflow.state.waitConnectProbeState = 0;
    context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    context.workflow.advancePollIndex(context.excluded, context.activeMaxIndex);
}
} // namespace app::presentation::polling





