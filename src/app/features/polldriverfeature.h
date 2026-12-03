#ifndef APP_FEATURES_POLLDRIVERFEATURE_H
#define APP_FEATURES_POLLDRIVERFEATURE_H

#include <functional>

#include <QtGlobal>

class QTimer;

namespace app::features
{
class PollDriverFeature
{
public:
    struct Context
    {
        QTimer* pollTimer = nullptr;
        int tabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        int broadcastResetPollHoldMs = 0;

        std::function<bool()> isTransportIdle;
        std::function<void()> tryAutoReconnect;
        std::function<void()> tickSettings;
        std::function<void()> tickActiveRange;
        std::function<void()> refreshActionButtonsState;
        std::function<void()> refreshTooltips;
        std::function<void()> onBroadcastResetReady;
    };

    void ResetBroadcastResetState();
    bool IsBroadcastResetInProgress() const { return broadcastResetInProgress_; }
    void BeginBroadcastReset(bool pollTimerWasActive, qint64 idleDeadlineMs);
    void SchedulePollingResumeDelay(qint64 nowMs, int holdMs);
    void MarkPollingTabEntered(
        int tabIndex, int pollBaseAddress, int activePollDeviceCount, qint64 nowMs, qint64 idleWaitMs);
    void Tick(const Context& context);

private:
    bool ProcessBroadcastReset(const Context& context, qint64 nowMs);
    bool ProcessResetResumeDelay(qint64 nowMs);
    bool ProcessPollingTabWarmup(const Context& context, qint64 nowMs);

    bool broadcastResetInProgress_ = false;
    bool broadcastResetPollTimerWasActive_ = false;
    qint64 broadcastResetIdleDeadlineMs_ = 0;
    qint64 broadcastResetResumeAtMs_ = 0;
    qint64 resetPollingResumeAtMs_ = 0;
    bool pollingTabEntryWarmupInProgress_ = false;
    qint64 pollingTabEntryIdleDeadlineMs_ = 0;
};
} // namespace app::features

#endif // APP_FEATURES_POLLDRIVERFEATURE_H
