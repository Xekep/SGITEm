#ifndef APP_UI_PRESENTERS_POLLING_POLLHEADERPRESENTER_H
#define APP_UI_PRESENTERS_POLLING_POLLHEADERPRESENTER_H

#include <QColor>
#include <QTableWidget>
#include <QItemSelectionModel>
#include <QVector>

namespace app::presentation::polling
{
class PollHeaderPresenter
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
} // namespace app::presentation::polling

#endif // APP_UI_PRESENTERS_POLLING_POLLHEADERPRESENTER_H



