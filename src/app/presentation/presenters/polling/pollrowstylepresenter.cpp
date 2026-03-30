#include "app/presentation/presenters/polling/pollrowstylepresenter.h"

#include <QBrush>

#include "app/ui/theme.h"

namespace app::presentation::polling
{
namespace
{
QColor degradedMarkColorForSignalLevel(int signalLevel)
{
    if (signalLevel <= 0)
        return ::ui::theme::kSignalDegradedRedMark;
    if (signalLevel == 1 || signalLevel == 2)
        return ::ui::theme::kSignalDegradedOrangeMark;
    if (signalLevel == 3)
        return ::ui::theme::kSignalDegradedYellowMark;
    return ::ui::theme::kNormal;
}

bool hasRowBackground(QTableWidget* table, int row, const QColor& color)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return false;

    const int columnCount = table->columnCount();
    if (columnCount <= 0)
        return false;

    for (int column = 0; column < columnCount; ++column)
    {
        if (table->cellWidget(row, column) != nullptr)
            continue;
        auto* item = table->item(row, column);
        if (item == nullptr)
            continue;
        if (item->background().color() != color)
            return false;
    }
    return true;
}
} // namespace

void PollRowStylePresenter::ClearRow(QTableWidget* table, int row) const
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    for (int column = 0; column < table->columnCount(); ++column)
    {
        auto* item = table->item(row, column);
        if (item != nullptr)
            item->setText("");
    }
}

void PollRowStylePresenter::SetRowColor(QTableWidget* table, int row, const QColor& color) const
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    for (int column = 0; column < table->columnCount(); ++column)
    {
        if (table->cellWidget(row, column) != nullptr)
            continue;
        auto* item = table->item(row, column);
        if (item != nullptr)
            item->setBackground(color);
    }
}

void PollRowStylePresenter::RedrawRows(const RedrawContext& context) const
{
    if (context.table == nullptr)
        return;

    context.table->blockSignals(true);
    const bool hasActive =
        context.activePollIndex >= 0 &&
        context.activePollIndex < context.table->rowCount() &&
        !(context.deviceStateAt ? context.deviceStateAt(context.activePollIndex).excluded : false);

    for (int row = 0; row < context.table->rowCount(); ++row)
    {
        const app::presentation::models::DeviceUiState state =
            context.deviceStateAt ? context.deviceStateAt(row) : app::presentation::models::DeviceUiState{};
        if (state.excluded)
            ClearRow(context.table, row);

        QColor color = state.excluded ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
        if (!state.excluded && state.stale)
            color = ::ui::theme::kStaleDataMark;
        else if (!state.excluded && state.noReply)
            color = ::ui::theme::kNoReply;
        else if (!state.excluded && state.degradedSignalLevel >= 0)
            color = degradedMarkColorForSignalLevel(state.degradedSignalLevel);
        else if (!state.excluded && state.connected && state.deprecatedProtocol)
            color = ::ui::theme::kLegacyMark;

        if (!hasRowBackground(context.table, row, color))
            SetRowColor(context.table, row, color);

        auto* headerItem = context.table->verticalHeaderItem(row);
        if (headerItem != nullptr)
        {
            const bool shouldHighlight = hasActive && row == context.activePollIndex;
            const QBrush target = shouldHighlight ? QBrush(::ui::theme::kRequest) : QBrush();
            if (headerItem->background() != target)
                headerItem->setBackground(target);
        }
    }
    context.table->blockSignals(false);
}
} // namespace app::presentation::polling


