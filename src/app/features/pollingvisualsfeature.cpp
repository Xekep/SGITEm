#include "app/features/pollingvisualsfeature.h"

#include <QTableWidget>
#include <QTableWidgetItem>

namespace app::features
{
void PollingVisualsFeature::Initialize(int rowCount)
{
    noReplyRows_.fill(false, rowCount);
    degradedSignalLevels_.fill(-1, rowCount);
    staleRows_.fill(false, rowCount);
    preservedRows_.fill(false, rowCount);
    preservedStates_.resize(rowCount);
}

void PollingVisualsFeature::ClearAllNoReply()
{
    noReplyRows_.fill(false);
}

void PollingVisualsFeature::ClearNoReplyFrom(int startRow)
{
    if (startRow < 0)
        startRow = 0;
    for (int row = startRow; row < noReplyRows_.size(); ++row)
        noReplyRows_[row] = false;
}

void PollingVisualsFeature::SetNoReply(int row, bool noReply)
{
    if (row >= 0 && row < noReplyRows_.size())
        noReplyRows_[row] = noReply;
}

void PollingVisualsFeature::SetDegradedSignalLevel(int row, int signalLevel)
{
    if (row >= 0 && row < degradedSignalLevels_.size())
        degradedSignalLevels_[row] = signalLevel;
}

void PollingVisualsFeature::ClearRowDegraded(int row)
{
    if (row >= 0 && row < degradedSignalLevels_.size())
        degradedSignalLevels_[row] = -1;
}

void PollingVisualsFeature::ClearAllDegraded()
{
    degradedSignalLevels_.fill(-1);
}

app::presentation::models::DeviceUiState PollingVisualsFeature::CurrentState(
    int row,
    const QVector<int>& excluded,
    const std::function<bool(int)>& connectedAt,
    const std::function<bool(int)>& deprecatedAt) const
{
    app::presentation::models::DeviceUiState state;
    if (row < 0)
        return state;

    state.excluded = excluded.contains(row);
    state.noReply = (row < noReplyRows_.size()) ? noReplyRows_[row] : false;
    state.degradedSignalLevel = (row < degradedSignalLevels_.size()) ? degradedSignalLevels_[row] : -1;
    state.stale = (row < staleRows_.size()) ? staleRows_[row] : false;
    if (connectedAt)
        state.connected = connectedAt(row);
    if (deprecatedAt)
        state.deprecatedProtocol = deprecatedAt(row);
    return state;
}

bool PollingVisualsFeature::HasVisibleData(int row,
                                           const QTableWidget* primaryTable,
                                           const QTableWidget* secondaryTable) const
{
    if (row < 0)
        return false;

    auto tableRowHasData = [row](const QTableWidget* table) {
        if (table == nullptr || row >= table->rowCount())
            return false;

        for (int column = 0; column < table->columnCount(); ++column)
        {
            const auto* item = table->item(row, column);
            if (item != nullptr && !item->text().trimmed().isEmpty())
                return true;
        }
        return false;
    };

    return tableRowHasData(primaryTable) || tableRowHasData(secondaryTable);
}

void PollingVisualsFeature::MarkRowsStaleForActiveRange(
    int activeCount,
    const QVector<int>& excluded,
    const std::function<bool(int)>& hasVisibleData)
{
    for (int row = 0; row < staleRows_.size(); ++row)
    {
        if (row < activeCount)
            MarkRowStale(row, excluded, hasVisibleData);
        else
            staleRows_[row] = false;
    }
}

void PollingVisualsFeature::MarkRowStale(
    int row,
    const QVector<int>& excluded,
    const std::function<bool(int)>& hasVisibleData)
{
    if (row < 0 || row >= staleRows_.size())
        return;
    staleRows_[row] = !excluded.contains(row) && hasVisibleData && hasVisibleData(row);
}

void PollingVisualsFeature::ClearRowStale(int row)
{
    if (row >= 0 && row < staleRows_.size())
        staleRows_[row] = false;
}

void PollingVisualsFeature::ClearAllStale()
{
    staleRows_.fill(false);
}

bool PollingVisualsFeature::IsRowStale(int row) const
{
    return row >= 0 && row < staleRows_.size() && staleRows_[row];
}

void PollingVisualsFeature::PreserveRowVisualState(int row, const app::presentation::models::DeviceUiState& state)
{
    if (row < 0 || row >= preservedRows_.size())
        return;

    preservedStates_[row] = state;
    preservedRows_[row] = true;
}

void PollingVisualsFeature::PreserveRowsForActiveRange(
    int activeCount,
    const QVector<int>& excluded,
    const std::function<app::presentation::models::DeviceUiState(int)>& stateAt)
{
    for (int row = 0; row < activeCount && row < preservedRows_.size(); ++row)
    {
        if (excluded.contains(row))
            continue;
        PreserveRowVisualState(row, stateAt(row));
    }
}

bool PollingVisualsFeature::HasPreservedState(int row) const
{
    return row >= 0 && row < preservedRows_.size() && preservedRows_[row];
}

app::presentation::models::DeviceUiState PollingVisualsFeature::PreservedState(int row) const
{
    if (row < 0 || row >= preservedStates_.size())
        return {};
    return preservedStates_[row];
}

void PollingVisualsFeature::ClearPreservedRow(int row)
{
    if (row < 0 || row >= preservedRows_.size())
        return;

    preservedRows_[row] = false;
    preservedStates_[row] = app::presentation::models::DeviceUiState{};
}

void PollingVisualsFeature::ClearAllPreserved()
{
    preservedRows_.fill(false);
    for (auto& state : preservedStates_)
        state = app::presentation::models::DeviceUiState{};
}

void PollingVisualsFeature::ApplyRowVisibility(QTableWidget* primaryTable,
                                               QTableWidget* secondaryTable,
                                               int activeCount,
                                               const QVector<int>& excluded) const
{
    const auto applyFor = [this, activeCount, &excluded](QTableWidget* table) {
        if (table == nullptr)
            return;

        for (int row = 0; row < table->rowCount(); ++row)
        {
            const bool hiddenByRange = row >= activeCount;
            const bool hiddenByExcluded = hideExcludedRows_ && row < activeCount && excluded.contains(row);
            table->setRowHidden(row, hiddenByRange || hiddenByExcluded);
        }
    };

    applyFor(primaryTable);
    applyFor(secondaryTable);
}

bool PollingVisualsFeature::ToggleHideExcludedRows()
{
    hideExcludedRows_ = !hideExcludedRows_;
    return hideExcludedRows_;
}

bool PollingVisualsFeature::HideExcludedRows() const
{
    return hideExcludedRows_;
}
} // namespace app::features
