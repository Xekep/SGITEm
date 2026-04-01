#include "app/orchestration/pollingtableorchestrator.h"

#include <QItemSelectionModel>
#include <QTableWidget>
#include <QTableWidgetItem>

#include "app/features/pollingvisualsfeature.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"
#include "app/ui/theme.h"

namespace app::orchestration
{
bool PollingTableOrchestrator::IsExcluded(const QVector<int>* excluded, int row)
{
    return excluded != nullptr && excluded->contains(row);
}

PollingTableOrchestrator::CachedTableRowState PollingTableOrchestrator::CaptureTableRow(QTableWidget* table, int row)
{
    CachedTableRowState state;
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return state;

    state.valid = true;
    state.texts.reserve(table->columnCount());
    state.backgrounds.reserve(table->columnCount());
    for (int column = 0; column < table->columnCount(); ++column)
    {
        const auto* item = table->item(row, column);
        state.texts.push_back(item != nullptr ? item->text() : QString());
        state.backgrounds.push_back(item != nullptr ? item->background().color() : QColor());
    }

    const auto* headerItem = table->verticalHeaderItem(row);
    if (headerItem != nullptr)
        state.headerText = headerItem->text();

    return state;
}

void PollingTableOrchestrator::ApplyCachedTableRow(QTableWidget* table,
                                                   int row,
                                                   const CachedTableRowState* state,
                                                   const QString& defaultHeader,
                                                   bool rowExcluded)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    const int columnCount = table->columnCount();
    for (int column = 0; column < columnCount; ++column)
    {
        auto* item = table->item(row, column);
        if (item == nullptr)
        {
            item = new QTableWidgetItem();
            table->setItem(row, column, item);
        }

        if (state != nullptr && state->valid && column < static_cast<int>(state->texts.size()))
        {
            item->setText(state->texts[column]);
            item->setBackground(
                rowExcluded
                    ? QBrush(::ui::theme::kDisabled)
                    : QBrush(state->backgrounds[column]));
        }
        else
        {
            item->setText(QString());
            item->setBackground(rowExcluded ? QBrush(::ui::theme::kDisabled) : QBrush(::ui::theme::kNormal));
        }
    }

    auto* headerItem = table->verticalHeaderItem(row);
    if (headerItem != nullptr)
        headerItem->setText((state != nullptr && state->valid) ? state->headerText : defaultHeader);
}

void PollingTableOrchestrator::CacheRowState(const CacheRowStateArgs& context)
{
    if (context.absoluteAddr < 0 ||
        context.absoluteAddr >= static_cast<int>(pollingRowCache_.size()) ||
        context.row < 0 ||
        context.row >= context.activeCount)
    {
        return;
    }

    auto& cache = pollingRowCache_[context.absoluteAddr];
    cache.valid = true;
    cache.noReply = context.noReply;
    cache.deprecatedProtocol = context.deprecatedProtocol;
    cache.work = CaptureTableRow(context.workTable, context.row);
    cache.calibration = CaptureTableRow(context.calibrationTable, context.row);
}

void PollingTableOrchestrator::RestoreRowsForCurrentRange(const RestoreRowsArgs& context)
{
    if (context.visuals == nullptr)
        return;

    context.visuals->ClearAllNoReply();
    context.visuals->ClearAllDegraded();
    context.visuals->ClearAllPreserved();

    for (int row = 0; row < context.activeCount; ++row)
    {
        const int absoluteAddr = context.baseAddr + row;
        const bool hasCache =
            absoluteAddr >= 0 &&
            absoluteAddr < static_cast<int>(pollingRowCache_.size()) &&
            pollingRowCache_[absoluteAddr].valid;
        const auto* cache = hasCache ? &pollingRowCache_[absoluteAddr] : nullptr;
        const bool rowExcluded = IsExcluded(context.excluded, row);

        ApplyCachedTableRow(
            context.workTable,
            row,
            cache != nullptr ? &cache->work : nullptr,
            QString::number(absoluteAddr),
            rowExcluded);
        ApplyCachedTableRow(
            context.calibrationTable,
            row,
            cache != nullptr ? &cache->calibration : nullptr,
            QString::number(absoluteAddr),
            rowExcluded);

        const bool noReply = cache != nullptr && cache->noReply;
        context.visuals->SetNoReply(row, noReply);
        context.visuals->SetDegradedSignalLevel(row, -1);

        app::presentation::models::DeviceUiState state;
        state.excluded = rowExcluded;
        state.noReply = noReply;
        state.degradedSignalLevel = -1;
        state.stale = context.visuals->IsRowStale(row);
        state.deprecatedProtocol = cache != nullptr && cache->deprecatedProtocol;
        context.visuals->PreserveRowVisualState(row, state);
    }

    for (int row = context.activeCount; row < context.workTable->rowCount(); ++row)
    {
        context.visuals->SetNoReply(row, false);
        context.visuals->SetDegradedSignalLevel(row, -1);
        context.visuals->ClearPreservedRow(row);
    }

    if (context.redrawAllTables)
        context.redrawAllTables();
}

void PollingTableOrchestrator::ApplyRowVisibility(const RowVisibilityArgs& context) const
{
    if (context.visuals == nullptr)
        return;

    context.visuals->ApplyRowVisibility(
        context.workTable,
        context.calibrationTable,
        context.activeCount,
        context.excluded != nullptr ? *context.excluded : QVector<int>{});
}

bool PollingTableOrchestrator::ToggleHideExcludedRows(const RowVisibilityArgs& context)
{
    if (context.visuals == nullptr)
        return false;

    const bool hidden = context.visuals->ToggleHideExcludedRows();
    ApplyRowVisibility(context);
    return hidden;
}

void PollingTableOrchestrator::SyncExcludedRowInteractivity(const SyncExcludedRowInteractivityArgs& context) const
{
    if (context.calibrationTable == nullptr)
        return;

    auto* selectionModel = context.calibrationTable->selectionModel();
    if (selectionModel != nullptr)
    {
        for (int row = 0; row < context.calibrationTable->rowCount(); ++row)
        {
            if (row >= context.activeCount || IsExcluded(context.excluded, row))
            {
                selectionModel->select(
                    context.calibrationTable->model()->index(row, 0),
                    QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
            }
        }
    }

    for (int row = 0; row < context.calibrationTable->rowCount(); ++row)
    {
        const bool selectable = row < context.activeCount && !IsExcluded(context.excluded, row);
        for (int column = 0; column < context.calibrationTable->columnCount(); ++column)
        {
            auto* item = context.calibrationTable->item(row, column);
            if (item == nullptr)
                continue;

            Qt::ItemFlags flags = item->flags();
            if (selectable)
                flags |= Qt::ItemIsSelectable;
            else
                flags &= ~Qt::ItemIsSelectable;
            item->setFlags(flags);
        }
    }

    if (context.onSelectionStateChanged)
        context.onSelectionStateChanged();
}

void PollingTableOrchestrator::RedrawRows(const RedrawRowsArgs& context) const
{
    if (context.table == nullptr || context.visuals == nullptr || context.rowStylePresenter == nullptr)
        return;

    app::presentation::polling::PollRowStylePresenter::RedrawContext redrawContext{
        context.table,
        context.activePollIndex,
        [visuals = context.visuals,
         excluded = context.excluded,
         connectedAt = context.connectedAt,
         deprecatedAt = context.deprecatedAt](int index) {
            if (visuals->HasPreservedState(index))
            {
                auto state = visuals->PreservedState(index);
                state.excluded = IsExcluded(excluded, index);
                return state;
            }

            return visuals->CurrentState(index, excluded != nullptr ? *excluded : QVector<int>{}, connectedAt, deprecatedAt);
        }
    };
    context.rowStylePresenter->RedrawRows(redrawContext);

    if (context.onAfterRedraw)
        context.onAfterRedraw();
}

void PollingTableOrchestrator::RedrawAllTables(const RedrawAllTablesArgs& context) const
{
    RedrawRows(context.work);
    RedrawRows(context.calibration);
}

void PollingTableOrchestrator::RedrawTableForTab(const RedrawTableForTabArgs& context) const
{
    if (context.tabIndex == context.workTabIndex)
        RedrawRows(context.work);
    else if (context.tabIndex == context.calibrationTabIndex)
        RedrawRows(context.calibration);
}
} // namespace app::orchestration
