#ifndef APP_UI_PRESENTERS_TABLEROWSTATEPRESENTER_H
#define APP_UI_PRESENTERS_TABLEROWSTATEPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>
#include <QColor>
#include <QVector>

class QTableWidget;

namespace app::presentation::presenters
{
class TableRowStatePresenter
{
public:
    static void ClearRow(QTableWidget* table, int row);
    static void SetRowColor(QTableWidget* table, int row, const QColor& color);
    static void RedrawRows(QTableWidget* table,
                           const QVector<int>& excludedRows,
                           int activePollRow,
                           const std::function<bool(int)>& isNoReplyRow,
                           const std::function<bool(int)>& isDeprecatedRow);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_TABLEROWSTATEPRESENTER_H



