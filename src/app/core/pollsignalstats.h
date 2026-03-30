#ifndef POLLSIGNALSTATS_H
#define POLLSIGNALSTATS_H

#include <QString>
#include <QVector>

namespace app::core
{
class PollSignalStats
{
public:
    explicit PollSignalStats(int addrSlots = 256);

    void setEnabled(bool enabled);
    bool isEnabled() const;

    void reset();
    void recordRequestIssued(int absoluteAddr);
    void recordSuccess(int absoluteAddr);
    void recordError(int absoluteAddr);

    int signalPercentForAddr(int absoluteAddr) const;
    int signalSamplesForAddr(int absoluteAddr) const;
    int signalLevelForAddr(int absoluteAddr) const;
    QString signalTooltipForAddr(int absoluteAddr) const;
    bool hasSuccessfulHistoryForAddr(int absoluteAddr) const;
    int errorBurstForAddr(int absoluteAddr) const;

private:
    void pruneForAddr(int absoluteAddr, qint64 nowMs);
    bool isAddrValid(int absoluteAddr) const;

    int addrSlots_ = 256;
    bool enabled_ = true;
    QVector<qint64> lastRequestIssuedMsByAddr_;
    QVector<QVector<qint64>> okTimestampsByAddr_;
    QVector<QVector<qint64>> errTimestampsByAddr_;
    QVector<QVector<int>> successLatenciesByAddrMs_;
    QVector<int> errBurstByAddr_;
};
} // namespace app::core

#endif // POLLSIGNALSTATS_H
