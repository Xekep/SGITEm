#include "app/presentation/controllers/devicepollingcontroller.h"

#include <algorithm>

namespace app::ui::controllers
{
namespace
{
constexpr int kTargetIntervalMs = 25;
constexpr int kMinIntervalMs = 10;
constexpr int kMaxIntervalMs = 1200;
}

void DevicePollingController::Reset()
{
    cycleClock.restart();
    initialized = true;
    dynamicIntervalMs = kTargetIntervalMs;
    successStreak = 0;
    failureStreak = 0;
    cycleStartAtMs = 0;
    nextAtMs = 0;
}

bool DevicePollingController::IsDue() const
{
    if (!initialized)
        return true;
    return cycleClock.elapsed() >= nextAtMs;
}

void DevicePollingController::BeginCycle()
{
    if (!initialized)
        Reset();
    cycleStartAtMs = cycleClock.elapsed();
}

void DevicePollingController::CompleteCycle(bool success)
{
    if (!initialized)
        Reset();

    const qint64 now = cycleClock.elapsed();
    Q_UNUSED(cycleStartAtMs);

    if (success)
    {
        successStreak = std::min(successStreak + 1, 1000);
        failureStreak = 0;
        if (successStreak >= 3)
        {
            const int step = std::max(1, kTargetIntervalMs / 8);
            dynamicIntervalMs = std::max(kMinIntervalMs, dynamicIntervalMs - step);
        }
    }
    else
    {
        failureStreak = std::min(failureStreak + 1, 1000);
        successStreak = 0;
        const int penaltyFactor = std::min(failureStreak, 4);
        const int penalty = std::max(5, (dynamicIntervalMs / 3) * penaltyFactor);
        dynamicIntervalMs = std::min(kMaxIntervalMs, dynamicIntervalMs + penalty);
    }

    dynamicIntervalMs = std::clamp(dynamicIntervalMs, kMinIntervalMs, kMaxIntervalMs);
    nextAtMs = now + dynamicIntervalMs;
}
} // namespace app::ui::controllers

