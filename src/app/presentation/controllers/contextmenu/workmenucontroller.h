#ifndef APP_UI_CONTROLLERS_CONTEXTMENU_WORKMENUCONTROLLER_H
#define APP_UI_CONTROLLERS_CONTEXTMENU_WORKMENUCONTROLLER_H

#include "app/presentation/namespacealiases.h"
#include <functional>
#include <optional>

#include <QPoint>

class QWidget;
class QTableWidget;

#include "app/presentation/controllers/contextmenu/menucoordinator.h"

namespace app::presentation::controllers
{
class WorkMenuController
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

    bool Handle(const Context& context) const;

private:
    MenuCoordinator menuCoordinator;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_CONTEXTMENU_WORKMENUCONTROLLER_H




