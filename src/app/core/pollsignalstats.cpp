#include "app/core/pollsignalstats.h"

#include <QDateTime>
#include <algorithm>
#include <cmath>

namespace app::core
{
namespace
{
constexpr qint64 kSignalStatsWindowMs = 60000;
constexpr int kSignalLatencySamplesCap = 240;
} // namespace

PollSignalStats::PollSignalStats(int addrSlots)
    : addrSlots_(std::max(1, addrSlots))
{
    lastRequestIssuedMsByAddr_.fill(0, addrSlots_);
    okTimestampsByAddr_.resize(addrSlots_);
    errTimestampsByAddr_.resize(addrSlots_);
    successLatenciesByAddrMs_.resize(addrSlots_);
    errBurstByAddr_.fill(0, addrSlots_);
}

void PollSignalStats::setEnabled(bool enabled)
{
    if (enabled_ == enabled)
        return;
    enabled_ = enabled;
    if (!enabled_)
        reset();
}

bool PollSignalStats::isEnabled() const
{
    return enabled_;
}

void PollSignalStats::reset()
{
    lastRequestIssuedMsByAddr_.fill(0);
    for (int addr = 0; addr < addrSlots_; ++addr)
    {
        okTimestampsByAddr_[addr].clear();
        errTimestampsByAddr_[addr].clear();
        successLatenciesByAddrMs_[addr].clear();
        errBurstByAddr_[addr] = 0;
    }
}

void PollSignalStats::recordRequestIssued(int absoluteAddr)
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return;
    lastRequestIssuedMsByAddr_[absoluteAddr] = QDateTime::currentMSecsSinceEpoch();
}

void PollSignalStats::recordSuccess(int absoluteAddr)
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    okTimestampsByAddr_[absoluteAddr].append(nowMs);
    errBurstByAddr_[absoluteAddr] = 0;
    const qint64 issuedMs = lastRequestIssuedMsByAddr_[absoluteAddr];
    if (issuedMs > 0 && nowMs >= issuedMs)
    {
        const int latencyMs = static_cast<int>(std::min<qint64>(nowMs - issuedMs, 30000));
        successLatenciesByAddrMs_[absoluteAddr].append(latencyMs);
    }
    pruneForAddr(absoluteAddr, nowMs);
}

void PollSignalStats::recordError(int absoluteAddr)
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    errTimestampsByAddr_[absoluteAddr].append(nowMs);
    errBurstByAddr_[absoluteAddr] = std::min(errBurstByAddr_[absoluteAddr] + 1, 1000);
    pruneForAddr(absoluteAddr, nowMs);
}

int PollSignalStats::signalPercentForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return 100;

    const int okCount = okTimestampsByAddr_[absoluteAddr].size();
    const int errCount = errTimestampsByAddr_[absoluteAddr].size();
    const int total = okCount + errCount;
    if (total <= 0)
        return 100;
    const double successRate = static_cast<double>(okCount) / static_cast<double>(total);
    return std::clamp(static_cast<int>(std::lround(successRate * 100.0)), 0, 100);
}

QString PollSignalStats::signalTooltipForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return {};

    const int okCount = okTimestampsByAddr_[absoluteAddr].size();
    const int errCount = errTimestampsByAddr_[absoluteAddr].size();
    const int total = okCount + errCount;
    const double errRatePct =
        (total > 0) ? (static_cast<double>(errCount) * 100.0 / static_cast<double>(total)) : 0.0;
    const int burst = errBurstByAddr_[absoluteAddr];

    int p95LatencyMs = 0;
    const auto& latencies = successLatenciesByAddrMs_[absoluteAddr];
    if (!latencies.isEmpty())
    {
        QVector<int> sorted = latencies;
        std::sort(sorted.begin(), sorted.end());
        const int maxIdx = static_cast<int>(sorted.size()) - 1;
        const int idx = std::clamp(static_cast<int>(std::ceil(sorted.size() * 0.95)) - 1, 0, maxIdx);
        p95LatencyMs = sorted[idx];
    }

    return QString("Доля ошибок: %1%\nСерия ошибок: %2\nЗадержка p95: %3 мс")
        .arg(errRatePct, 0, 'f', 1)
        .arg(burst)
        .arg(p95LatencyMs);
}

void PollSignalStats::pruneForAddr(int absoluteAddr, qint64 nowMs)
{
    auto& okTs = okTimestampsByAddr_[absoluteAddr];
    while (!okTs.isEmpty() && (nowMs - okTs.front()) > kSignalStatsWindowMs)
        okTs.removeFirst();

    auto& errTs = errTimestampsByAddr_[absoluteAddr];
    while (!errTs.isEmpty() && (nowMs - errTs.front()) > kSignalStatsWindowMs)
        errTs.removeFirst();

    auto& latencies = successLatenciesByAddrMs_[absoluteAddr];
    while (latencies.size() > kSignalLatencySamplesCap)
        latencies.removeFirst();
}

bool PollSignalStats::isAddrValid(int absoluteAddr) const
{
    return absoluteAddr >= 0 && absoluteAddr < addrSlots_;
}
} // namespace app::core
