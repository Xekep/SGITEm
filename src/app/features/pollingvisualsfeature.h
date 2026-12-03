#ifndef APP_FEATURES_POLLINGVISUALSFEATURE_H
#define APP_FEATURES_POLLINGVISUALSFEATURE_H

#include <functional>

#include <QVector>

#include "app/presentation/models/deviceuistate.h"

class QTableWidget;

namespace app::features
{
class PollingVisualsFeature
{
public:
    void Initialize(int rowCount);

    void ClearAllNoReply();
    void ClearNoReplyFrom(int startRow);
    void SetNoReply(int row, bool noReply);
    void SetDegradedSignalLevel(int row, int signalLevel);
    void ClearRowDegraded(int row);
    void ClearAllDegraded();

    app::presentation::models::DeviceUiState CurrentState(
        int row,
        const QVector<int>& excluded,
        const std::function<bool(int)>& connectedAt,
        const std::function<bool(int)>& deprecatedAt) const;

    bool HasVisibleData(int row, const QTableWidget* primaryTable, const QTableWidget* secondaryTable) const;

    void MarkRowsStaleForActiveRange(
        int activeCount,
        const QVector<int>& excluded,
        const std::function<bool(int)>& hasVisibleData);
    void MarkRowStale(
        int row,
        const QVector<int>& excluded,
        const std::function<bool(int)>& hasVisibleData);
    void ClearRowStale(int row);
    void ClearAllStale();
    bool IsRowStale(int row) const;

    void PreserveRowVisualState(int row, const app::presentation::models::DeviceUiState& state);
    void PreserveRowsForActiveRange(
        int activeCount,
        const QVector<int>& excluded,
        const std::function<app::presentation::models::DeviceUiState(int)>& stateAt);
    bool HasPreservedState(int row) const;
    app::presentation::models::DeviceUiState PreservedState(int row) const;
    void ClearPreservedRow(int row);
    void ClearAllPreserved();

    void ApplyRowVisibility(QTableWidget* primaryTable,
                            QTableWidget* secondaryTable,
                            int activeCount,
                            const QVector<int>& excluded) const;
    bool ToggleHideExcludedRows();
    bool HideExcludedRows() const;
    void SetHideExcludedRows(bool hide) { hideExcludedRows_ = hide; }

private:
    QVector<bool> noReplyRows_;
    QVector<int> degradedSignalLevels_;
    QVector<bool> staleRows_;
    QVector<bool> preservedRows_;
    QVector<app::presentation::models::DeviceUiState> preservedStates_;
    bool hideExcludedRows_ = false;
};
} // namespace app::features

#endif // APP_FEATURES_POLLINGVISUALSFEATURE_H
