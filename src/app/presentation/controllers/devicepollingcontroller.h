#ifndef DEVICEPOLLINGCONTROLLER_H
#define DEVICEPOLLINGCONTROLLER_H

#include <QElapsedTimer>

namespace app::ui::controllers
{
class DevicePollingController
{
public:
    void Reset();
    bool IsDue() const;
    void BeginCycle();
    void CompleteCycle(bool success);

private:
    QElapsedTimer cycleClock;
    bool initialized = false;
    qint64 nextAtMs = 0;
    qint64 cycleStartAtMs = 0;
    int dynamicIntervalMs = 25;
    int successStreak = 0;
    int failureStreak = 0;
};
} // namespace app::ui::controllers

#endif // DEVICEPOLLINGCONTROLLER_H
