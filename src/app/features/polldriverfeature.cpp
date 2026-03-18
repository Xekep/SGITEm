#include "app/features/polldriverfeature.h"

#include <QDateTime>
#include <QTimer>

#include "device/devicebackend.h"
#include "utils/tracelogger.h"

namespace app::features
{
void PollDriverFeature::ResetBroadcastResetState()
{
    broadcastResetInProgress_ = false;
    broadcastResetPollTimerWasActive_ = false;
    broadcastResetIdleDeadlineMs_ = 0;
    broadcastResetResumeAtMs_ = 0;
    resetPollingResumeAtMs_ = 0;
}

void PollDriverFeature::BeginBroadcastReset(bool pollTimerWasActive, qint64 idleDeadlineMs)
{
    broadcastResetInProgress_ = true;
    broadcastResetPollTimerWasActive_ = pollTimerWasActive;
    broadcastResetIdleDeadlineMs_ = idleDeadlineMs;
    broadcastResetResumeAtMs_ = 0;
    resetPollingResumeAtMs_ = 0;
}

void PollDriverFeature::SchedulePollingResumeDelay(qint64 nowMs, int holdMs)
{
    resetPollingResumeAtMs_ = std::max(resetPollingResumeAtMs_, nowMs + holdMs);
}

void PollDriverFeature::MarkPollingTabEntered(
    int tabIndex, int pollBaseAddress, int activePollDeviceCount, qint64 nowMs, qint64 idleWaitMs)
{
    pollingTabEntryWarmupInProgress_ = true;
    pollingTabEntryIdleDeadlineMs_ = nowMs + idleWaitMs;
    utils::TraceLogger::Write("tabflow",
        QString("polling-tab-enter tab=%1 base=%2 active=%3")
            .arg(tabIndex)
            .arg(pollBaseAddress)
            .arg(activePollDeviceCount));
}

void PollDriverFeature::Tick(const Context& context)
{
    if (context.tryAutoReconnect)
        context.tryAutoReconnect();

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (ProcessBroadcastReset(context, nowMs))
        return;

    if (ProcessResetResumeDelay(nowMs))
        return;

    if (context.tickSettings)
        context.tickSettings();

    const bool pollingTabActive =
        context.tabIndex == context.workTabIndex || context.tabIndex == context.calibrationTabIndex;
    if (!pollingTabActive)
    {
        if (context.tickInactiveRange)
            context.tickInactiveRange();
        return;
    }

    if (ProcessPollingTabWarmup(context, nowMs))
        return;

    if (context.tickActiveRange)
        context.tickActiveRange();
    if (context.refreshTooltips)
        context.refreshTooltips();
}

bool PollDriverFeature::ProcessBroadcastReset(const Context& context, qint64 nowMs)
{
    if (!broadcastResetInProgress_)
        return false;

    if (broadcastResetResumeAtMs_ > 0)
    {
        if (nowMs < broadcastResetResumeAtMs_)
            return true;

        if (!broadcastResetPollTimerWasActive_ && context.pollTimer != nullptr && context.pollTimer->isActive())
            context.pollTimer->stop();
        ResetBroadcastResetState();
        return true;
    }

    const bool transportIdle = context.deviceBackend != nullptr &&
                               context.deviceBackend->IsTransportIdle(context.deviceSessionCount);
    if (!transportIdle && nowMs < broadcastResetIdleDeadlineMs_)
        return true;

    if (context.onBroadcastResetReady)
        context.onBroadcastResetReady();
    broadcastResetResumeAtMs_ = nowMs + context.broadcastResetPollHoldMs;
    return true;
}

bool PollDriverFeature::ProcessResetResumeDelay(qint64 nowMs)
{
    if (resetPollingResumeAtMs_ <= 0)
        return false;
    if (nowMs < resetPollingResumeAtMs_)
        return true;

    resetPollingResumeAtMs_ = 0;
    return false;
}

bool PollDriverFeature::ProcessPollingTabWarmup(const Context& context, qint64 nowMs)
{
    if (!pollingTabEntryWarmupInProgress_)
        return false;

    const bool transportIdle = context.deviceBackend != nullptr &&
                               context.deviceBackend->IsTransportIdle(context.deviceSessionCount);
    if (!transportIdle && nowMs < pollingTabEntryIdleDeadlineMs_)
    {
        if (context.refreshActionButtonsState)
            context.refreshActionButtonsState();
        return true;
    }

    pollingTabEntryWarmupInProgress_ = false;
    pollingTabEntryIdleDeadlineMs_ = 0;
    utils::TraceLogger::Write("tabflow",
        QString("polling-tab-idle-ready tab=%1").arg(context.tabIndex));
    return false;
}
} // namespace app::features
