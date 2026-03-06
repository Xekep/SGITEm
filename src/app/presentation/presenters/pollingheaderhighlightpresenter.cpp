#include "app/presentation/presenters/pollingheaderhighlightpresenter.h"

#include <QBrush>

namespace app::ui::presenters
{
void PollingHeaderHighlightPresenter::Apply(QTableWidget* table,
                                            QItemSelectionModel* selectionModel,
                                            int activePollRow,
                                            const QVector<int>& excludedRows,
                                            const QColor& invertedBackground,
                                            const QColor& invertedForeground,
                                            const QColor& activePollForeground) const
{
    if (table == nullptr)
        return;

    const int selectedCount = selectionModel != nullptr ? selectionModel->selectedRows().count() : 0;
    const bool invertHeaders = selectedCount > 1;
    const bool hasActivePollRow =
        activePollRow >= 0 &&
        activePollRow < table->rowCount() &&
        !excludedRows.contains(activePollRow);

    for (int row = 0; row < table->rowCount(); ++row)
    {
        auto* headerItem = table->verticalHeaderItem(row);
        if (headerItem == nullptr)
            continue;

        const bool isSelected = selectionModel != nullptr &&
                                selectionModel->isRowSelected(row, QModelIndex());
        if (invertHeaders && isSelected)
        {
            headerItem->setBackground(QBrush(invertedBackground));
            const bool isActivePollRow = hasActivePollRow && row == activePollRow;
            headerItem->setForeground(QBrush(isActivePollRow ? activePollForeground : invertedForeground));
        }
        else
        {
            headerItem->setBackground(QBrush());
            headerItem->setForeground(QBrush());
        }
    }
}
} // namespace app::ui::presenters
