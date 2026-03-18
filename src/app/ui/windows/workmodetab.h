#ifndef APP_UI_TABS_WORKMODETAB_H
#define APP_UI_TABS_WORKMODETAB_H

#include <functional>
#include <optional>

class QLabel;
class QPoint;
class QTableWidget;

namespace Ui
{
class MainWindow;
}

namespace app::ui::tabs
{
class WorkModeTab
{
public:
    explicit WorkModeTab(Ui::MainWindow* ui);

    void SetupLayout();

    std::optional<int> ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const;
    QTableWidget* Table() const;

private:
    Ui::MainWindow* ui_ = nullptr;
    QLabel* helperLabel_ = nullptr;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_WORKMODETAB_H
