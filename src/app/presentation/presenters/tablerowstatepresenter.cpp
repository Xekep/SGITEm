#include "app/presentation/presenters/tablerowstatepresenter.h"

#include <QBrush>
#include <QTableWidget>

#include "app/ui/theme.h"

namespace app::presentation::presenters
{
void TableRowStatePresenter::ClearRow(QTableWidget* table, int row)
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

void TableRowStatePresenter::SetRowColor(QTableWidget* table, int row, const QColor& color)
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

void TableRowStatePresenter::RedrawRows(QTableWidget* table,
                                        const QVector<int>& excludedRows,
                                        int activePollRow,
                                        const std::function<bool(int)>& isNoReplyRow,
                                        const std::function<bool(int)>& isDeprecatedRow)
{
    if (table == nullptr)
        return;

    table->blockSignals(true);
    for (int row = 0; row < table->rowCount(); ++row)
    {
        QColor color = excludedRows.contains(row) ? ::ui::theme::kDisabled : ::ui::theme::kNormal;

        const bool noReply = (isNoReplyRow != nullptr && isNoReplyRow(row));
        if (!excludedRows.contains(row) && noReply)
            color = ::ui::theme::kNoReply;
        else if (!excludedRows.contains(row) && isDeprecatedRow != nullptr && isDeprecatedRow(row))
            color = ::ui::theme::kLegacyMark;

        SetRowColor(table, row, color);

        auto* headerItem = table->verticalHeaderItem(row);
        if (headerItem != nullptr)
            headerItem->setBackground(QBrush());
    }

    if (activePollRow >= 0 &&
        activePollRow < table->rowCount() &&
        !excludedRows.contains(activePollRow))
    {
        auto* headerItem = table->verticalHeaderItem(activePollRow);
        if (headerItem != nullptr)
            headerItem->setBackground(::ui::theme::kRequest);
    }
    table->blockSignals(false);
}
} // namespace app::presentation::presenters




