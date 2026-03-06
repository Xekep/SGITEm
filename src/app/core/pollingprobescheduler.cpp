#include "app/core/pollingprobescheduler.h"

#include <algorithm>

namespace app::core
{
PollingProbeScheduler::PollingProbeScheduler(int addrSlots)
    : addrSlots_(std::max(1, addrSlots))
{
    noReplyStreaksByAddr_.fill(0, addrSlots_);
    deferredPollTicksByAddr_.fill(0, addrSlots_);
    recoveryBoostPollsByAddr_.fill(0, addrSlots_);
}

void PollingProbeScheduler::ResetAll()
{
    noReplyStreaksByAddr_.fill(0);
    deferredPollTicksByAddr_.fill(0);
    recoveryBoostPollsByAddr_.fill(0);
    consecutiveProbeScheduled_ = 0;
}

void PollingProbeScheduler::ResetForNonPolledAddrs(int baseAddr,
                                                   int activeDeviceCount,
                                                   const QVector<int>& excluded)
{
    QVector<bool> activeAddrMask(addrSlots_, false);
    for (int row = 0; row < activeDeviceCount; ++row)
    {
        if (excluded.contains(row))
            continue;
        const int absoluteAddr = baseAddr + row;
        if (!IsAddrValid(absoluteAddr))
            continue;
        activeAddrMask[absoluteAddr] = true;
    }

    for (int absoluteAddr = 0; absoluteAddr < addrSlots_; ++absoluteAddr)
    {
        if (activeAddrMask[absoluteAddr])
            continue;
        noReplyStreaksByAddr_[absoluteAddr] = 0;
        deferredPollTicksByAddr_[absoluteAddr] = 0;
        recoveryBoostPollsByAddr_[absoluteAddr] = 0;
    }

    if (HasReadyHighPriorityInRange(baseAddr, activeDeviceCount, excluded))
        consecutiveProbeScheduled_ = 0;
}

bool PollingProbeScheduler::ShouldDeferInRange(int absoluteAddr,
                                               int baseAddr,
                                               int activeDeviceCount,
                                               const QVector<int>& excluded)
{
    if (!IsAddrValid(absoluteAddr))
        return false;

    if (recoveryBoostPollsByAddr_[absoluteAddr] > 0)
        return false;

    if (IsDeferred(absoluteAddr))
        return true;

    if (!IsLowPriority(absoluteAddr))
        return false;

    if (consecutiveProbeScheduled_ >= kMaxConsecutiveProbePolls &&
        HasReadyHighPriorityInRange(baseAddr, activeDeviceCount, excluded))
    {
        deferredPollTicksByAddr_[absoluteAddr] = std::max(deferredPollTicksByAddr_[absoluteAddr], 1);
        return true;
    }

    return false;
}

void PollingProbeScheduler::ConsumeDeferred(int absoluteAddr)
{
    if (!IsAddrValid(absoluteAddr))
        return;
    if (deferredPollTicksByAddr_[absoluteAddr] > 0)
        --deferredPollTicksByAddr_[absoluteAddr];
}

void PollingProbeScheduler::MarkNoReply(int absoluteAddr)
{
    if (!IsAddrValid(absoluteAddr))
        return;

    noReplyStreaksByAddr_[absoluteAddr] = std::min(noReplyStreaksByAddr_[absoluteAddr] + 1, 1000);
    recoveryBoostPollsByAddr_[absoluteAddr] = 0;
    if (noReplyStreaksByAddr_[absoluteAddr] >= kNoReplySuspectThreshold)
    {
        const int level = std::min(noReplyStreaksByAddr_[absoluteAddr] - kNoReplySuspectThreshold, 5);
        const int baseDeferTicks = std::min(kProbeBaseDeferTicks << level, kProbeMaxDeferTicks);
        const int jitter = absoluteAddr % 3;
        const int deferTicks = std::min(baseDeferTicks + jitter, kProbeMaxDeferTicks);
        deferredPollTicksByAddr_[absoluteAddr] = deferTicks;
    }
}

void PollingProbeScheduler::MarkSuccess(int absoluteAddr)
{
    if (!IsAddrValid(absoluteAddr))
        return;

    const bool wasDegraded = (noReplyStreaksByAddr_[absoluteAddr] >= kNoReplySuspectThreshold) ||
                             (deferredPollTicksByAddr_[absoluteAddr] > 0);
    noReplyStreaksByAddr_[absoluteAddr] = 0;
    deferredPollTicksByAddr_[absoluteAddr] = 0;
    if (wasDegraded)
        recoveryBoostPollsByAddr_[absoluteAddr] = kRecoveryBoostPolls;
}

void PollingProbeScheduler::OnScheduled(int absoluteAddr)
{
    if (!IsAddrValid(absoluteAddr))
        return;

    if (IsLowPriority(absoluteAddr) && recoveryBoostPollsByAddr_[absoluteAddr] <= 0)
        ++consecutiveProbeScheduled_;
    else
        consecutiveProbeScheduled_ = 0;

    if (recoveryBoostPollsByAddr_[absoluteAddr] > 0)
        --recoveryBoostPollsByAddr_[absoluteAddr];
}

bool PollingProbeScheduler::IsDeferred(int absoluteAddr) const
{
    if (!IsAddrValid(absoluteAddr))
        return false;
    return deferredPollTicksByAddr_[absoluteAddr] > 0;
}

bool PollingProbeScheduler::IsLowPriority(int absoluteAddr) const
{
    if (!IsAddrValid(absoluteAddr))
        return false;
    return noReplyStreaksByAddr_[absoluteAddr] >= kNoReplySuspectThreshold;
}

bool PollingProbeScheduler::HasReadyHighPriorityInRange(int baseAddr,
                                                        int activeDeviceCount,
                                                        const QVector<int>& excluded) const
{
    for (int row = 0; row < activeDeviceCount; ++row)
    {
        if (excluded.contains(row))
            continue;
        const int absoluteAddr = baseAddr + row;
        if (!IsAddrValid(absoluteAddr))
            continue;
        if (deferredPollTicksByAddr_[absoluteAddr] > 0)
            continue;
        if (!IsLowPriority(absoluteAddr))
            return true;
    }
    return false;
}

bool PollingProbeScheduler::IsAddrValid(int absoluteAddr) const
{
    return absoluteAddr >= 0 && absoluteAddr < addrSlots_;
}
} // namespace app::core
