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
    if (context.table == nullptr || context.excludedRows == nullptr || context.noReplyRows == nullptr)
        return;

    context.table->blockSignals(true);
    for (int row = 0; row < context.table->rowCount(); ++row)
    {
        QColor color = context.excludedRows->contains(row) ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
        const bool noReply = (row >= 0 && row < context.noReplyRows->size()) ? context.noReplyRows->at(row) : false;
        if (!context.excludedRows->contains(row) && noReply)
            color = ::ui::theme::kNoReply;
        else if (!context.excludedRows->contains(row) &&
                 context.isConnected &&
                 context.isDeprecatedProtocol &&
                 context.isConnected(row) &&
                 context.isDeprecatedProtocol(row))
            color = ::ui::theme::kLegacyMark;

        SetRowColor(context.table, row, color);
        auto* headerItem = context.table->verticalHeaderItem(row);
        if (headerItem != nullptr)
            headerItem->setBackground(QBrush());
    }

    if (context.activePollIndex >= 0 &&
        context.activePollIndex < context.table->rowCount() &&
        !context.excludedRows->contains(context.activePollIndex))
    {
        auto* headerItem = context.table->verticalHeaderItem(context.activePollIndex);
        if (headerItem != nullptr)
            headerItem->setBackground(::ui::theme::kRequest);
    }
    context.table->blockSignals(false);
}
} // namespace app::ui::presenters
