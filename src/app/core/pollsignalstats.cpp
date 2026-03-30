#include "app/core/pollsignalstats.h"

#include <QDateTime>
#include <algorithm>
#include <cmath>

namespace app::core
{
namespace
{
constexpr qint64 kSignalStatsWindowMs = 10000;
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

int PollSignalStats::signalSamplesForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return 0;
    return okTimestampsByAddr_[absoluteAddr].size() + errTimestampsByAddr_[absoluteAddr].size();
}

int PollSignalStats::signalLevelForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return -1;

    const int samples = signalSamplesForAddr(absoluteAddr);
    if (samples <= 0)
        return -1;

    const int percent = signalPercentForAddr(absoluteAddr);
    const int burst = errBurstByAddr_[absoluteAddr];
    if (burst >= 4 || percent < 40)
        return 0;
    if (percent < 70)
        return 1;
    if (percent < 90)
        return 2;
    if (percent < 98)
        return 3;
    return 4;
}

QString PollSignalStats::signalTooltipForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return {};

    const int okCount = okTimestampsByAddr_[absoluteAddr].size();
    const int errCount = errTimestampsByAddr_[absoluteAddr].size();
    const int total = okCount + errCount;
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

    const int level = signalLevelForAddr(absoluteAddr);
    const int percent = signalPercentForAddr(absoluteAddr);
    const QString state =
        (level >= 4) ? "Стабильно" :
        (level == 3) ? "Почти стабильно" :
        (level == 2) ? "Иногда не отвечает" :
        (level == 1) ? "Иногда отвечает" :
        "Связи нет";

    return QString("Состояние: %1 | Успех: %2% (%3)\nСерия ошибок: %4 | p95: %5 мс")
        .arg(state)
        .arg(percent)
        .arg(total)
        .arg(burst)
        .arg(p95LatencyMs);
}

bool PollSignalStats::hasSuccessfulHistoryForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return false;
    return !okTimestampsByAddr_[absoluteAddr].isEmpty();
}

int PollSignalStats::errorBurstForAddr(int absoluteAddr) const
{
    if (!enabled_ || !isAddrValid(absoluteAddr))
        return 0;
    return errBurstByAddr_[absoluteAddr];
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
