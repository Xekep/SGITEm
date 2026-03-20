#include "app/presentation/controllers/polling/pollcadencecontroller.h"

#include <algorithm>

namespace app::presentation::polling
{
namespace
{
// Do not add an extra app-level pause on a healthy network:
// the main poll timer already ticks every 15 ms and acts as the natural guard.
constexpr int kTargetIntervalMs = 0;
constexpr int kMinIntervalMs = 0;
constexpr int kMaxIntervalMs = 1200;
}

void PollCadenceController::Reset()
{
    cycleClock.restart();
    initialized = true;
    dynamicIntervalMs = kTargetIntervalMs;
    successStreak = 0;
    failureStreak = 0;
    cycleStartAtMs = 0;
    nextAtMs = 0;
}

bool PollCadenceController::IsDue() const
{
    if (!initialized)
        return true;
    return cycleClock.elapsed() >= nextAtMs;
}

void PollCadenceController::BeginCycle()
{
    if (!initialized)
        Reset();
    cycleStartAtMs = cycleClock.elapsed();
}

void PollCadenceController::CompleteCycle(bool success)
{
    if (!initialized)
        Reset();

    const qint64 now = cycleClock.elapsed();
    Q_UNUSED(cycleStartAtMs);

    if (success)
    {
        successStreak = std::min(successStreak + 1, 1000);
        failureStreak = 0;
        // Recover quickly to immediate polling after any successful response.
        const int step = std::max(2, kTargetIntervalMs / 4);
        dynamicIntervalMs = std::max(kMinIntervalMs, dynamicIntervalMs - step);
    }
    else
    {
        failureStreak = std::min(failureStreak + 1, 1000);
        successStreak = 0;
        // Do not globally penalize mixed networks (alive + dead devices):
        // per-address backoff is handled by polling priority/defer logic.
        // Apply only a tiny guard penalty when failures are sustained.
        if (failureStreak >= 10)
            dynamicIntervalMs = std::min(kMaxIntervalMs, dynamicIntervalMs + 5);
    }

    dynamicIntervalMs = std::clamp(dynamicIntervalMs, kMinIntervalMs, kMaxIntervalMs);
    nextAtMs = now + dynamicIntervalMs;
}
} // namespace app::presentation::polling




