#include "app/presentation/controllers/worktabcontroller.h"

namespace app::ui::controllers
{
bool WorkTabController::HandleContextMenu(const Context& context) const
{
    if (context.row < 0 || context.table == nullptr || context.parent == nullptr)
        return false;
    if (!context.isExcluded || !context.isConnected || !context.serialAt)
        return false;
    if (context.isExcluded(context.row) || !context.isConnected(context.row))
        return false;

    const auto serial = context.serialAt(context.row);
    if (!serial.has_value())
        return false;

    ContextMenuCoordinator::WorkContext menuContext;
    menuContext.row = context.row;
    menuContext.pollBaseAddress = context.pollBaseAddress;
    menuContext.table = context.table;
    menuContext.pos = context.pos;
    menuContext.serial = *serial;
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.onShowTempCompChart = context.onShowTempCompChart;
    menuContext.onShowSystemInfo = context.onShowSystemInfo;
    menuContext.onResetDevice = context.onResetDevice;
    menuCoordinator.HandleWorkMenu(menuContext, context.parent);
    return true;
}
} // namespace app::ui::controllers
