#ifndef POLLINGHEADERHIGHLIGHTPRESENTER_H
#define POLLINGHEADERHIGHLIGHTPRESENTER_H

#include <QColor>
#include <QTableWidget>
#include <QItemSelectionModel>
#include <QVector>

namespace app::ui::presenters
{
class PollingHeaderHighlightPresenter
{
public:
    void Apply(QTableWidget* table,
               QItemSelectionModel* selectionModel,
               int activePollRow,
               const QVector<int>& excludedRows,
               const QColor& invertedBackground,
               const QColor& invertedForeground,
               const QColor& activePollBackground,
               const QColor& activePollForeground) const;
};
} // namespace app::ui::presenters

#endif // POLLINGHEADERHIGHLIGHTPRESENTER_H
