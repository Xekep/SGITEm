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
    struct CacheRowStateArgs
    {
        int absoluteAddr = 0;
        int row = 0;
        int activeCount = 0;
        bool noReply = false;
        bool deprecatedProtocol = false;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
    };

    struct RestoreRowsArgs
    {
        int activeCount = 0;
        int baseAddr = 0;
        const QVector<int>* excluded = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        app::features::PollingVisualsFeature* visuals = nullptr;
        std::function<void()> redrawAllTables;
    };

    struct RowVisibilityArgs
    {
        int activeCount = 0;
        const QVector<int>* excluded = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        app::features::PollingVisualsFeature* visuals = nullptr;
    };

    struct SyncExcludedRowInteractivityArgs
    {
        QTableWidget* calibrationTable = nullptr;
        int activeCount = 0;
        const QVector<int>* excluded = nullptr;
        std::function<void()> onSelectionStateChanged;
    };

    struct RedrawRowsArgs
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

    struct RedrawAllTablesArgs
    {
        RedrawRowsArgs work;
        RedrawRowsArgs calibration;
    };

    struct RedrawTableForTabArgs
    {
        int tabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        RedrawRowsArgs work;
        RedrawRowsArgs calibration;
    };

    void CacheRowState(const CacheRowStateArgs& context);
    void RestoreRowsForCurrentRange(const RestoreRowsArgs& context);
    void ApplyRowVisibility(const RowVisibilityArgs& context) const;
    bool ToggleHideExcludedRows(const RowVisibilityArgs& context);
    void SyncExcludedRowInteractivity(const SyncExcludedRowInteractivityArgs& context) const;
    void RedrawRows(const RedrawRowsArgs& context) const;
    void RedrawAllTables(const RedrawAllTablesArgs& context) const;
    void RedrawTableForTab(const RedrawTableForTabArgs& context) const;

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
