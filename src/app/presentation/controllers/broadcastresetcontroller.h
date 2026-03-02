#ifndef APP_UI_CONTROLLERS_BROADCASTRESETCONTROLLER_H
#define APP_UI_CONTROLLERS_BROADCASTRESETCONTROLLER_H

#include <functional>

namespace app::ui::controllers
{
class BroadcastResetController
{
public:
    struct Context
    {
        bool pollTimerWasActive = false;
        int pollTickMs = 0;
        int transportIdleTimeoutMs = 1500;
        int holdAfterResetMs = 0;
        int activeDeviceCount = 0;

        std::function<void()> stopPollTimer;
        std::function<void()> startPollTimer;
        std::function<void()> clearOperationQueue;
        std::function<void()> resetPollingController;
        std::function<void()> setSendRequestMode;
        std::function<void()> resetPollIndex;
        std::function<void()> resetWaitConnectState;
        std::function<void(int)> primeWarmupBudgets;
        std::function<void(const char*)> setStatus;
        std::function<void()> disconnectAllSessions;
        std::function<void()> resetDeviceBroadcast;
        std::function<bool()> isTransportIdle;
        std::function<void()> idleWaitStep;
        std::function<void()> clearNoReplyRows;
        std::function<void()> onSuccess;
        std::function<void()> holdAfterReset;
    };

    void Run(Context& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_BROADCASTRESETCONTROLLER_H
