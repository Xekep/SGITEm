#ifndef APP_UI_CONTROLLERS_POLLING_POLLCADENCECONTROLLER_H
#define APP_UI_CONTROLLERS_POLLING_POLLCADENCECONTROLLER_H

#include "app/presentation/namespacealiases.h"
#include <QElapsedTimer>

namespace app::presentation::controllers
{
class PollCadenceController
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
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_POLLING_POLLCADENCECONTROLLER_H




