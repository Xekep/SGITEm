#ifndef APP_FEATURES_POLLINGSIGNALFEATURE_H
#define APP_FEATURES_POLLINGSIGNALFEATURE_H

#include <QVector>

#include "app/core/pollsignalstats.h"
#include "app/core/pollingprobescheduler.h"

class QTableWidget;

namespace app::features
{
class PollingSignalFeature
{
public:
    struct SetupContext
    {
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        int workSignalColumn = -1;
        int calibrationSignalColumn = -1;
        int signalColumnWidthPx = 0;
    };

    void Setup(const SetupContext& context);
    void EnsureColumns(const QString& title);
    void RecordRequestIssued(int absoluteAddr);
    void RecordSuccess(int absoluteAddr);
    void RecordError(int absoluteAddr);
    void UpdateCellsForRow(int row, int absoluteAddr, int activeCount, const QVector<int>& excluded);
    void RefreshTooltipsForCurrentRange(int baseAddr, int activeCount, const QVector<int>& excluded);
    void RefreshVisibleTooltipAtCursor(int baseAddr, int activeCount, const QVector<int>& excluded);
    void RefreshCellsForCurrentRange(int baseAddr,
                                     int activeCount,
                                     const QVector<int>& excluded,
                                     bool preserveExcluded = false);
    void ResetStats();
    void ResetScheduling();
    void ApplyEnabled(bool enabled, int baseAddr, int activeCount, const QVector<int>& excluded);

    bool ShouldDeferInRange(int absoluteAddr,
                            int baseAddr,
                            int activeDeviceCount,
                            const QVector<int>& excluded);
    void ConsumeDeferred(int absoluteAddr);
    void MarkNoReply(int absoluteAddr);
    void MarkSuccess(int absoluteAddr);
    void OnScheduled(int absoluteAddr);
    void ResetForNonPolledAddrs(int baseAddr, int activeDeviceCount, const QVector<int>& excluded);
    bool ShouldKeepLastDataOnNoReply(int absoluteAddr) const;
    int TransientNoReplyTintSignalLevel(int absoluteAddr) const;

    bool ConsumeTooltipRefreshDue(qint64 nowMs, qint64 intervalMs);

private:
    int SignalColumnForTable(const QTableWidget* table) const;
    void UpdateSignalCell(QTableWidget* table,
                          int row,
                          int absoluteAddr,
                          int activeCount,
                          const QVector<int>& excluded);

private:
    QTableWidget* workTable_ = nullptr;
    QTableWidget* calibrationTable_ = nullptr;
    int workSignalColumn_ = -1;
    int calibrationSignalColumn_ = -1;
    int signalColumnWidthPx_ = 0;
    qint64 tooltipLastRefreshMs_ = 0;
    app::core::PollSignalStats pollSignalStats_;
    app::core::PollingProbeScheduler pollingProbeScheduler_;
};
} // namespace app::features

#endif // APP_FEATURES_POLLINGSIGNALFEATURE_H
