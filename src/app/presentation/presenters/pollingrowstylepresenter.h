#ifndef APP_UI_PRESENTERS_POLLINGROWSTYLEPRESENTER_H
#define APP_UI_PRESENTERS_POLLINGROWSTYLEPRESENTER_H

#include <functional>
#include <QColor>
#include <QTableWidget>
#include <QVector>

namespace app::ui::presenters
{
class PollingRowStylePresenter
{
public:
    struct RedrawContext
    {
        QTableWidget* table = nullptr;
        const QVector<int>* excludedRows = nullptr;
        const QVector<bool>* noReplyRows = nullptr;
        int activePollIndex = -1;
        std::function<bool(int)> isConnected;
        std::function<bool(int)> isDeprecatedProtocol;
    };

    void ClearRow(QTableWidget* table, int row) const;
    void SetRowColor(QTableWidget* table, int row, const QColor& color) const;
    void RedrawRows(const RedrawContext& context) const;
};
} // namespace app::ui::presenters

#endif // APP_UI_PRESENTERS_POLLINGROWSTYLEPRESENTER_H
