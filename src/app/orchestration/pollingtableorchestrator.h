#ifndef APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H

#include <array>
#include <functional>
#include <vector>

#include <QColor>
#include <QString>
#include <QVector>

class QTableWidget;

namespace app::features
{
class PollingVisualsFeature;
}

namespace app::presentation::polling
{
class PollRowStylePresenter;
}

namespace app::orchestration
{
class PollingTableOrchestrator
{
public:
    struct CacheRowStateContext
    {
        int absoluteAddr = 0;
        int row = 0;
        int activeCount = 0;
        bool noReply = false;
        bool deprecatedProtocol = false;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
    };

    struct RestoreRowsContext
    {
        int activeCount = 0;
        int baseAddr = 0;
        const QVector<int>* excluded = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        app::features::PollingVisualsFeature* visuals = nullptr;
        std::function<void()> redrawAllTables;
    };

    struct RowVisibilityContext
    {
        int activeCount = 0;
        const QVector<int>* excluded = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        app::features::PollingVisualsFeature* visuals = nullptr;
    };

    struct SyncExcludedRowInteractivityContext
    {
        QTableWidget* calibrationTable = nullptr;
        int activeCount = 0;
        const QVector<int>* excluded = nullptr;
        std::function<void()> onSelectionStateChanged;
    };

    struct RedrawRowsContext
    {
        QTableWidget* table = nullptr;
        int activePollIndex = -1;
        const QVector<int>* excluded = nullptr;
        app::features::PollingVisualsFeature* visuals = nullptr;
        app::presentation::polling::PollRowStylePresenter* rowStylePresenter = nullptr;
        std::function<bool(int)> connectedAt;
        std::function<bool(int)> deprecatedAt;
        std::function<void()> onAfterRedraw;
    };

    struct RedrawAllTablesContext
    {
        RedrawRowsContext work;
        RedrawRowsContext calibration;
    };

    struct RedrawTableForTabContext
    {
        int tabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        RedrawRowsContext work;
        RedrawRowsContext calibration;
    };

    void CacheRowState(const CacheRowStateContext& context);
    void RestoreRowsForCurrentRange(const RestoreRowsContext& context);
    void ApplyRowVisibility(const RowVisibilityContext& context) const;
    bool ToggleHideExcludedRows(const RowVisibilityContext& context);
    void SyncExcludedRowInteractivity(const SyncExcludedRowInteractivityContext& context) const;
    void RedrawRows(const RedrawRowsContext& context) const;
    void RedrawAllTables(const RedrawAllTablesContext& context) const;
    void RedrawTableForTab(const RedrawTableForTabContext& context) const;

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

    static bool IsExcluded(const QVector<int>* excluded, int row);
    static CachedTableRowState CaptureTableRow(QTableWidget* table, int row);
    static void ApplyCachedTableRow(QTableWidget* table,
                                    int row,
                                    const CachedTableRowState* state,
                                    const QString& defaultHeader,
                                    bool rowExcluded);

private:
    std::array<CachedPollingRowState, kMaxAbsoluteAddrCount> pollingRowCache_{};
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGTABLEORCHESTRATOR_H
