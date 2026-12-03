#include "app/orchestration/pollingtableorchestrator.h"

#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMouseEvent>
#include <QTableWidget>
#include <QTableWidgetItem>

#include <algorithm>
#include <utility>

#include "app/features/pollingvisualsfeature.h"
#include "app/ui/theme.h"
#include "domain/sensordiscovery.h"

namespace app::orchestration
{
PollingTableOrchestrator::PollingTableOrchestrator(app::features::PollingVisualsFeature& visuals)
    : visuals_(visuals)
{
}

void PollingTableOrchestrator::Bind(QTableWidget& work, QTableWidget& calibration, const int& pollIndex,
                                    std::function<bool(int)> connectedAt, std::function<bool(int)> deprecatedAt,
                                    Callbacks callbacks)
{
    work_ = &work;
    calibration_ = &calibration;
    pollIndex_ = &pollIndex;
    connectedAt_ = std::move(connectedAt);
    deprecatedAt_ = std::move(deprecatedAt);
    callbacks_ = std::move(callbacks);
}

void PollingTableOrchestrator::SetRange(int baseAddress, int activeCount)
{
    baseAddress_ = baseAddress;
    const int rows = work_ != nullptr ? work_->rowCount() : 0;
    activeCount_ = std::clamp(activeCount, 0, rows);
    excludedRows_.clear();
    for (int row = 0; row < rows; ++row)
    {
        if (row >= activeCount_ || excludedAddresses_.contains(AddressAt(row)))
            excludedRows_.append(row);
    }
}

void PollingTableOrchestrator::RefreshRange(int baseAddress, int activeCount)
{
    SetRange(baseAddress, activeCount);
    if (work_ == nullptr || calibration_ == nullptr)
        return;

    for (auto* table : {work_, calibration_})
    {
        table->setUpdatesEnabled(false);
        table->viewport()->setUpdatesEnabled(false);
    }

    ApplyRowVisibility();
    RestoreRowsForCurrentRange();
    if (callbacks_.refreshSignalCells)
        callbacks_.refreshSignalCells();
    SyncExcludedRowInteractivity();

    for (auto* table : {work_, calibration_})
    {
        table->setUpdatesEnabled(true);
        table->viewport()->setUpdatesEnabled(true);
        table->viewport()->update();
    }
    if (callbacks_.refreshStopwatch)
        callbacks_.refreshStopwatch();
}

void PollingTableOrchestrator::ApplyDiscoveredAddresses(const QVector<int>& addresses)
{
    if (addresses.isEmpty())
        return;

    if (calibration_ != nullptr)
        calibration_->clearSelection();

    const QSet<int> found(addresses.cbegin(), addresses.cend());
    for (int address = domain::sensor_discovery::kFirstAddress; address <= domain::sensor_discovery::kLastAddress; ++address)
    {
        if (found.contains(address))
            excludedAddresses_.remove(address);
        else
            excludedAddresses_.insert(address);
    }

    const auto [first, last] = std::minmax_element(addresses.cbegin(), addresses.cend());
    visuals_.SetHideExcludedRows(true);
    visuals_.ClearAllStale();
    RefreshRange(*first, *last - *first + 1);
    MarkActiveRowsStale();
    RedrawAllTables();
}

bool PollingTableOrchestrator::SetRowExcluded(int row, bool excluded)
{
    if (row < 0 || row >= activeCount_ || excludedRows_.contains(row) == excluded)
        return false;

    visuals_.ClearRowStale(row);
    if (excluded)
    {
        excludedAddresses_.insert(AddressAt(row));
        excludedRows_.append(row);
    }
    else
    {
        excludedAddresses_.remove(AddressAt(row));
        excludedRows_.removeAll(row);
        visuals_.SetNoReply(row, false);
    }

    for (auto* table : {work_, calibration_})
    {
        if (excluded)
            rowStyle_.ClearRow(table, row);
        rowStyle_.SetRowColor(table, row, excluded ? ::ui::theme::kDisabled : ::ui::theme::kNormal);
    }
    return true;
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

void PollingTableOrchestrator::CacheRowState(int address, int row, bool noReply, bool deprecatedProtocol)
{
    if (address < 0 || address >= kMaxAbsoluteAddrCount || row < 0 || row >= activeCount_)
        return;

    auto& cache = pollingRowCache_[address];
    cache.valid = true;
    cache.noReply = noReply;
    cache.deprecatedProtocol = deprecatedProtocol;
    cache.work = CaptureTableRow(work_, row);
    cache.calibration = CaptureTableRow(calibration_, row);
}

void PollingTableOrchestrator::RestoreRowsForCurrentRange()
{
    if (work_ == nullptr || calibration_ == nullptr)
        return;

    visuals_.ClearAllNoReply();
    visuals_.ClearAllDegraded();
    visuals_.ClearAllPreserved();

    for (int row = 0; row < activeCount_; ++row)
    {
        const int absoluteAddr = AddressAt(row);
        const bool hasCache =
            absoluteAddr >= 0 &&
            absoluteAddr < static_cast<int>(pollingRowCache_.size()) &&
            pollingRowCache_[absoluteAddr].valid;
        const auto* cache = hasCache ? &pollingRowCache_[absoluteAddr] : nullptr;
        const bool rowExcluded = excludedRows_.contains(row);

        ApplyCachedTableRow(
            work_,
            row,
            cache != nullptr ? &cache->work : nullptr,
            QString::number(absoluteAddr),
            rowExcluded);
        ApplyCachedTableRow(
            calibration_,
            row,
            cache != nullptr ? &cache->calibration : nullptr,
            QString::number(absoluteAddr),
            rowExcluded);

        const bool noReply = cache != nullptr && cache->noReply;
        visuals_.SetNoReply(row, noReply);
        visuals_.SetDegradedSignalLevel(row, -1);

        app::presentation::models::DeviceUiState state;
        state.excluded = rowExcluded;
        state.noReply = noReply;
        state.degradedSignalLevel = -1;
        state.stale = visuals_.IsRowStale(row);
        state.deprecatedProtocol = cache != nullptr && cache->deprecatedProtocol;
        visuals_.PreserveRowVisualState(row, state);
    }

    for (int row = activeCount_; row < work_->rowCount(); ++row)
    {
        visuals_.SetNoReply(row, false);
        visuals_.SetDegradedSignalLevel(row, -1);
        visuals_.ClearPreservedRow(row);
    }

    RedrawAllTables();
}

void PollingTableOrchestrator::ApplyRowVisibility() const
{
    visuals_.ApplyRowVisibility(work_, calibration_, activeCount_, excludedRows_);
}

bool PollingTableOrchestrator::HasVisibleData(int row) const
{
    return visuals_.HasVisibleData(row, work_, calibration_);
}

void PollingTableOrchestrator::MarkRowStale(int row)
{
    if (row < 0 || row >= activeCount_)
        return;

    visuals_.ClearPreservedRow(row);
    visuals_.MarkRowStale(row, excludedRows_, [this](int index) { return HasVisibleData(index); });
}

void PollingTableOrchestrator::MarkActiveRowsStale(bool clearPreserved)
{
    if (clearPreserved)
        visuals_.ClearAllPreserved();
    visuals_.MarkRowsStaleForActiveRange(activeCount_, excludedRows_,
                                      [this](int index) { return HasVisibleData(index); });
}

bool PollingTableOrchestrator::ToggleHideExcludedRows()
{
    const bool hidden = visuals_.ToggleHideExcludedRows();
    ApplyRowVisibility();
    return hidden;
}

void PollingTableOrchestrator::SyncExcludedRowInteractivity() const
{
    if (calibration_ == nullptr)
        return;

    auto* selectionModel = calibration_->selectionModel();
    if (selectionModel != nullptr)
    {
        for (int row = 0; row < calibration_->rowCount(); ++row)
        {
            if (row >= activeCount_ || excludedRows_.contains(row))
            {
                selectionModel->select(
                    calibration_->model()->index(row, 0),
                    QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
            }
        }
    }

    for (int row = 0; row < calibration_->rowCount(); ++row)
    {
        const bool selectable = row < activeCount_ && !excludedRows_.contains(row);
        for (int column = 0; column < calibration_->columnCount(); ++column)
        {
            auto* item = calibration_->item(row, column);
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

    if (callbacks_.refreshActionButtons)
        callbacks_.refreshActionButtons();
    RefreshCalibrationHeader();
}

void PollingTableOrchestrator::RedrawRows(QTableWidget& table) const
{
    rowStyle_.RedrawRows({
        &table,
        *pollIndex_,
        [this](int row) {
            if (visuals_.HasPreservedState(row))
            {
                auto state = visuals_.PreservedState(row);
                state.excluded = excludedRows_.contains(row);
                return state;
            }

            return visuals_.CurrentState(row, excludedRows_, connectedAt_, deprecatedAt_);
        }
    });

    if (&table == calibration_)
        RefreshCalibrationHeader();
}

void PollingTableOrchestrator::RedrawAllTables() const
{
    if (work_ != nullptr && calibration_ != nullptr)
    {
        RedrawRows(*work_);
        RedrawRows(*calibration_);
    }
}

void PollingTableOrchestrator::RefreshCalibrationHeader() const
{
    if (calibration_ == nullptr)
        return;

    const auto palette = calibration_->window()->palette();
    header_.Apply(calibration_, calibration_->selectionModel(), *pollIndex_, excludedRows_,
                  palette.color(QPalette::WindowText), palette.color(QPalette::Base),
                  ::ui::theme::kRequest, ::ui::theme::kRequest);
}

void PollingTableOrchestrator::ResetHeader(QTableWidget& table, bool clear) const
{
    for (int row = 0; row < table.rowCount(); ++row)
    {
        if (auto* item = table.verticalHeaderItem(row))
            item->setText(clear ? QString{} : QString::number(AddressAt(row)));
    }
}

bool PollingTableOrchestrator::ApplyExclusion(int row, bool excluded)
{
    if (!SetRowExcluded(row, excluded))
        return false;

    if (callbacks_.onRowChanged)
        callbacks_.onRowChanged(row, excluded);
    ApplyRowVisibility();
    return true;
}

void PollingTableOrchestrator::RefreshAfterExclusion(QTableWidget* activeTable, bool refreshStopwatch) const
{
    SyncExcludedRowInteractivity();
    if (activeTable == calibration_ && callbacks_.refreshCalibrationSelection)
        callbacks_.refreshCalibrationSelection();
    if (refreshStopwatch && callbacks_.refreshStopwatch)
        callbacks_.refreshStopwatch();
}

bool PollingTableOrchestrator::HandleHeaderDragEvent(QObject* watched, QEvent* event, QTableWidget* activeTable)
{
    if (event == nullptr || work_ == nullptr || calibration_ == nullptr)
        return false;

    auto* workHeader = work_->verticalHeader();
    auto* calibrationHeader = calibration_->verticalHeader();
    if (watched != workHeader->viewport() && watched != calibrationHeader->viewport())
        return false;

    const auto refresh = [this, activeTable](bool refreshStopwatch) {
        if (activeTable != nullptr)
            RedrawRows(*activeTable);
        RefreshAfterExclusion(activeTable, refreshStopwatch);
    };
    const app::presentation::controllers::HeaderDragSelectionController::Context context{
        workHeader,
        calibrationHeader,
        [this](QHeaderView*) { return activeCount_; },
        [this](int row, QHeaderView*) { return excludedRows_.contains(row); },
        [this](int row, QHeaderView*, bool excluded) { ApplyExclusion(row, excluded); },
        [this, &refresh](int row, QHeaderView*) {
            ApplyExclusion(row, !excludedRows_.contains(row));
            refresh(true);
        },
        [&refresh](QHeaderView*) { refresh(false); }
    };
    return headerDragSelectionController_.HandleEvent(watched, event, context);
}

std::optional<int> PollingTableOrchestrator::HandleBulkExcludeEvent(QObject* watched, QEvent* event,
                                                                    QTableWidget* activeTable, int sessionCount)
{
    if (event == nullptr || event->type() != QEvent::MouseButtonDblClick ||
        work_ == nullptr || calibration_ == nullptr)
        return std::nullopt;
    if (static_cast<QMouseEvent*>(event)->button() != Qt::RightButton)
        return std::nullopt;
    if (watched != work_->horizontalHeader()->viewport() &&
        watched != calibration_->horizontalHeader()->viewport())
        return std::nullopt;

    int excludedCount = 0;
    const int count = std::min(activeCount_, sessionCount);
    for (int row = 0; row < count; ++row)
    {
        if (!excludedRows_.contains(row) && connectedAt_ && !connectedAt_(row) &&
            ApplyExclusion(row, true))
        {
            ++excludedCount;
        }
    }
    RedrawAllTables();
    RefreshAfterExclusion(activeTable, true);
    return excludedCount;
}
} // namespace app::orchestration
