#ifndef APP_UI_PRESENTERS_POLLING_POLLROWSTYLEPRESENTER_H
#define APP_UI_PRESENTERS_POLLING_POLLROWSTYLEPRESENTER_H

#include <functional>
#include <QColor>
#include <QTableWidget>

#include "app/presentation/models/deviceuistate.h"

namespace app::ui::presenters
{
class PollRowStylePresenter
{
public:
    struct RedrawContext
    {
        QTableWidget* table = nullptr;
        int activePollIndex = -1;
        std::function<app::ui::models::DeviceUiState(int)> deviceStateAt;
    };

    void ClearRow(QTableWidget* table, int row) const;
    void SetRowColor(QTableWidget* table, int row, const QColor& color) const;
    void RedrawRows(const RedrawContext& context) const;
};
} // namespace app::ui::presenters

#endif // APP_UI_PRESENTERS_POLLING_POLLROWSTYLEPRESENTER_H
