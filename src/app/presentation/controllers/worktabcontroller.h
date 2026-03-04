#ifndef APP_UI_CONTROLLERS_WORKTABCONTROLLER_H
#define APP_UI_CONTROLLERS_WORKTABCONTROLLER_H

#include <functional>
#include <optional>

#include <QPoint>

class QWidget;
class QTableWidget;

#include "app/presentation/controllers/contextmenucoordinator.h"

namespace app::ui::controllers
{
class WorkTabController
{
public:
    struct Context
    {
        int row = -1;
        int pollBaseAddress = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<std::optional<uint>(int)> serialAt;
        std::function<void(int)> onShowTempCompChart;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
    };

    bool HandleContextMenu(const Context& context) const;

private:
    ContextMenuCoordinator menuCoordinator;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_WORKTABCONTROLLER_H
