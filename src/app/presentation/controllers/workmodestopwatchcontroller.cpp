#include "app/presentation/controllers/workmodestopwatchcontroller.h"

#include <algorithm>

namespace app::presentation::controllers
{
namespace
{
constexpr qint64 kTriggerHighlightDurationMs = 450;
}

void WorkModeStopwatchController::Start()
{
    active_ = true;
    triggeredMs_.clear();
    lastRenderBucket_ = -1;
    elapsed_.restart();
    startedAtMonotonicMs_ = elapsed_.msecsSinceReference();
}

void WorkModeStopwatchController::Clear()
{
    active_ = false;
    triggeredMs_.clear();
    startedAtMonotonicMs_ = 0;
    lastRenderBucket_ = -1;
}

bool WorkModeStopwatchController::IsActive() const
{
    return active_;
}

bool WorkModeStopwatchController::RegisterTriggeredIfNeeded(int absoluteAddr, qint64 tripStartedMonotonicMs)
{
    if (!active_ || absoluteAddr < 0 || tripStartedMonotonicMs <= 0)
        return false;
    if (triggeredMs_.contains(absoluteAddr))
        return false;

    triggeredMs_[absoluteAddr] = std::max<qint64>(0, tripStartedMonotonicMs - startedAtMonotonicMs_);
    return true;
}

WorkModeStopwatchController::RowPresentation WorkModeStopwatchController::PresentRow(
    int absoluteAddr, bool connected, bool excluded) const
{
    RowPresentation presentation{};
    if (absoluteAddr < 0 || !connected || excluded)
        return presentation;

    if (const auto it = triggeredMs_.find(absoluteAddr); it != triggeredMs_.end())
    {
        presentation.text = FormatElapsed(it->second);
        presentation.triggered = true;
        presentation.accented = IsRecentlyTriggered(absoluteAddr);
        return presentation;
    }

    if (active_)
        presentation.text = FormatElapsed(CurrentElapsedMs());
    return presentation;
}

qint64 WorkModeStopwatchController::CurrentElapsedMs() const
{
    return active_ && elapsed_.isValid() ? elapsed_.elapsed() : 0;
}

qint64 WorkModeStopwatchController::CurrentRenderBucket() const
{
    return CurrentElapsedMs() / 100;
}

bool WorkModeStopwatchController::ShouldSkipRefresh(bool force, bool stateChanged) const
{
    return !force && !stateChanged && CurrentRenderBucket() == lastRenderBucket_;
}

void WorkModeStopwatchController::MarkRendered()
{
    lastRenderBucket_ = active_ ? CurrentRenderBucket() : -1;
}

bool WorkModeStopwatchController::IsRecentlyTriggered(int absoluteAddr) const
{
    if (!active_)
        return false;

    const auto it = triggeredMs_.find(absoluteAddr);
    if (it == triggeredMs_.end())
        return false;

    return std::max<qint64>(0, CurrentElapsedMs() - it->second) < kTriggerHighlightDurationMs;
}

QString WorkModeStopwatchController::FormatElapsed(qint64 elapsedMs)
{
    const qint64 totalTenths = std::max<qint64>(0, elapsedMs) / 100;
    const qint64 minutes = totalTenths / 600;
    const qint64 seconds = (totalTenths / 10) % 60;
    const qint64 tenths = totalTenths % 10;
    return QStringLiteral("%1:%2.%3")
        .arg(minutes, 2, 10, QChar(u'0'))
        .arg(seconds, 2, 10, QChar(u'0'))
        .arg(tenths);
}
} // namespace app::presentation::controllers
