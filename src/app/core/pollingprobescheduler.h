#ifndef APP_CORE_POLLINGPROBESCHEDULER_H
#define APP_CORE_POLLINGPROBESCHEDULER_H

#include <QVector>

namespace app::core
{
class PollingProbeScheduler
{
public:
    explicit PollingProbeScheduler(int addrSlots = 256);

    void ResetAll();
    void ResetForNonPolledAddrs(int baseAddr, int activeDeviceCount, const QVector<int>& excluded);

    bool ShouldDeferInRange(int absoluteAddr,
                            int baseAddr,
                            int activeDeviceCount,
                            const QVector<int>& excluded);
    void ConsumeDeferred(int absoluteAddr);
    void MarkNoReply(int absoluteAddr);
    void MarkSuccess(int absoluteAddr);
    void OnScheduled(int absoluteAddr);

private:
    bool IsDeferred(int absoluteAddr) const;
    bool IsLowPriority(int absoluteAddr) const;
    bool HasReadyHighPriorityInRange(int baseAddr, int activeDeviceCount, const QVector<int>& excluded) const;
    bool IsAddrValid(int absoluteAddr) const;

private:
    int addrSlots_ = 256;
    QVector<int> noReplyStreaksByAddr_;
    QVector<int> deferredPollTicksByAddr_;
    QVector<int> recoveryBoostPollsByAddr_;
    int consecutiveProbeScheduled_ = 0;

    static constexpr int kNoReplySuspectThreshold = 2;
    static constexpr int kProbeBaseDeferTicks = 1;
    static constexpr int kProbeMaxDeferTicks = 24;
    static constexpr int kRecoveryBoostPolls = 0;
    static constexpr int kMaxConsecutiveProbePolls = 1;
};
} // namespace app::core

#endif // APP_CORE_POLLINGPROBESCHEDULER_H
