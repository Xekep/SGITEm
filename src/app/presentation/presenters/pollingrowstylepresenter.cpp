#include "app/presentation/presenters/pollingrowstylepresenter.h"

#include <QBrush>

#include "app/ui/theme.h"

namespace app::ui::presenters
{
void PollingRowStylePresenter::ClearRow(QTableWidget* table, int row) const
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

void PollingRowStylePresenter::SetRowColor(QTableWidget* table, int row, const QColor& color) const
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    for (int column = 0; column < table->columnCount(); ++column)
    {
        auto* item = table->item(row, column);
        if (item != nullptr)
            item->setBackground(color);
    }
}

void PollingRowStylePresenter::RedrawRows(const RedrawContext& context) const
{
    if (context.table == nullptr)
        return;

    context.table->blockSignals(true);
    for (int row = 0; row < context.table->rowCount(); ++row)
    {
        const app::ui::models::DeviceUiState state =
            context.deviceStateAt ? context.deviceStateAt(row) : app::ui::models::DeviceUiState{};
        QColor color = state.excluded ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
        if (!state.excluded && state.noReply)
            color = ::ui::theme::kNoReply;
        else if (!state.excluded && state.connected && state.deprecatedProtocol)
            color = ::ui::theme::kLegacyMark;

        SetRowColor(context.table, row, color);
        auto* headerItem = context.table->verticalHeaderItem(row);
        if (headerItem != nullptr)
            headerItem->setBackground(QBrush());
    }

    if (context.activePollIndex >= 0 &&
        context.activePollIndex < context.table->rowCount() &&
        !(context.deviceStateAt ? context.deviceStateAt(context.activePollIndex).excluded : false))
    {
        auto* headerItem = context.table->verticalHeaderItem(context.activePollIndex);
        if (headerItem != nullptr)
            headerItem->setBackground(::ui::theme::kRequest);
    }
    context.table->blockSignals(false);
}
} // namespace app::ui::presenters
