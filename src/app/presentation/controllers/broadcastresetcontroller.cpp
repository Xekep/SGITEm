#include "app/presentation/controllers/broadcastresetcontroller.h"

#include <QElapsedTimer>

namespace app::ui::controllers
{
void BroadcastResetController::Run(Context& context) const
{
    if (context.pollTimerWasActive && context.stopPollTimer)
        context.stopPollTimer();

    if (context.clearOperationQueue)
        context.clearOperationQueue();
    if (context.resetPollingController)
        context.resetPollingController();
    if (context.setSendRequestMode)
        context.setSendRequestMode();
    if (context.resetPollIndex)
        context.resetPollIndex();
    if (context.resetWaitConnectState)
        context.resetWaitConnectState();
    if (context.setStatus)
        context.setStatus("Широковещательный сброс датчиков");

    if (context.disconnectAllSessions)
        context.disconnectAllSessions();
    if (context.resetDeviceBroadcast)
        context.resetDeviceBroadcast();
    if (context.disconnectAllSessions)
        context.disconnectAllSessions();

    QElapsedTimer idleWait;
    idleWait.start();
    while (context.isTransportIdle && !context.isTransportIdle() &&
           idleWait.elapsed() < context.transportIdleTimeoutMs)
    {
        if (context.idleWaitStep)
            context.idleWaitStep();
    }

    if (context.clearNoReplyRows)
        context.clearNoReplyRows();
    if (context.primeWarmupBudgets)
        context.primeWarmupBudgets(context.activeDeviceCount);
    if (context.onSuccess)
        context.onSuccess();

    if (context.holdAfterReset)
        context.holdAfterReset();

    if (context.pollTimerWasActive && context.startPollTimer)
        context.startPollTimer();
}
} // namespace app::ui::controllers
