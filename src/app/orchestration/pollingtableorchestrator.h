#ifndef APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include <QColor>
#include <QSet>
#include <QString>
#include <QVector>

#include "app/presentation/controllers/headerdragselectioncontroller.h"
#include "app/presentation/presenters/polling/pollheaderpresenter.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"

class QObject;
class QEvent;
class QTableWidget;

namespace app::features
{
class PollingVisualsFeature;
}

namespace app::orchestration
{
class PollingTableOrchestrator
{
public:
    struct Callbacks
    {
        std::function<void(int row, bool excluded)> onRowChanged;
        std::function<void()> refreshSignalCells;
        std::function<void()> refreshActionButtons;
        std::function<void()> refreshCalibrationSelection;
        std::function<void()> refreshStopwatch;
    };

    explicit PollingTableOrchestrator(app::features::PollingVisualsFeature& visuals);

    void Bind(QTableWidget& work, QTableWidget& calibration, const int& pollIndex,
              std::function<bool(int)> connectedAt, std::function<bool(int)> deprecatedAt,
              Callbacks callbacks = {});
    void SetRange(int baseAddress, int activeCount);
    void RefreshRange(int baseAddress, int activeCount);
    void ApplyDiscoveredAddresses(const QVector<int>& addresses);
    QTableWidget* WorkTable() const { return work_; }
    QTableWidget* CalibrationTable() const { return calibration_; }
    int ActiveCount() const { return activeCount_; }
    int AddressAt(int row) const { return baseAddress_ + row; }
    const QVector<int>& ExcludedRows() const { return excludedRows_; }
    bool SetRowExcluded(int row, bool excluded);

    void CacheRowState(int address, int row, bool noReply, bool deprecatedProtocol);
    void RestoreRowsForCurrentRange();
    void MarkRowStale(int row);
    void MarkActiveRowsStale(bool clearPreserved = true);
    void ApplyRowVisibility() const;
    bool ToggleHideExcludedRows();
    void SyncExcludedRowInteractivity() const;
    void RedrawRows(QTableWidget& table) const;
    void RedrawAllTables() const;
    void RefreshCalibrationHeader() const;
    void ResetHeader(QTableWidget& table, bool clear) const;
    bool HandleHeaderDragEvent(QObject* watched, QEvent* event, QTableWidget* activeTable);
    std::optional<int> HandleBulkExcludeEvent(QObject* watched, QEvent* event, QTableWidget* activeTable,
                                              int sessionCount);

private:
    struct CachedTableRowState
    {
        bool valid = false;
        std::vector<QString> texts;
        std::vector<QColor> backgrounds;
        QString headerText;
    };

    struct CachedPollingRowState
    {
        bool valid = false;
        bool noReply = false;
        bool deprecatedProtocol = false;
        CachedTableRowState work;
        CachedTableRowState calibration;
    };

    static constexpr int kMaxAbsoluteAddrCount = 248;

    static CachedTableRowState CaptureTableRow(QTableWidget* table, int row);
    static void ApplyCachedTableRow(QTableWidget* table, int row, const CachedTableRowState* state,
                                    const QString& defaultHeader, bool rowExcluded);
    bool HasVisibleData(int row) const;
    bool ApplyExclusion(int row, bool excluded);
    void RefreshAfterExclusion(QTableWidget* activeTable, bool refreshStopwatch) const;

    app::features::PollingVisualsFeature& visuals_;
    app::presentation::controllers::HeaderDragSelectionController headerDragSelectionController_;
    app::presentation::polling::PollRowStylePresenter rowStyle_;
    app::presentation::polling::PollHeaderPresenter header_;
    QTableWidget* work_ = nullptr;
    QTableWidget* calibration_ = nullptr;
    const int* pollIndex_ = nullptr;
    std::function<bool(int)> connectedAt_;
    std::function<bool(int)> deprecatedAt_;
    Callbacks callbacks_;
    int baseAddress_ = 1;
    int activeCount_ = 0;
    QSet<int> excludedAddresses_;
    QVector<int> excludedRows_;
    std::array<CachedPollingRowState, kMaxAbsoluteAddrCount> pollingRowCache_{};
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H
