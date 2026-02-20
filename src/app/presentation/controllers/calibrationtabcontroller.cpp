#include "app/presentation/controllers/calibrationtabcontroller.h"

namespace app::ui::controllers
{
bool CalibrationTabController::HandleContextMenu(const Context& context) const
{
    if (context.row < 0 || context.table == nullptr || context.parent == nullptr)
        return false;
    if (!context.isExcluded || !context.isConnected || !context.serialAt || !context.sensorTypeAt)
        return false;
    if (context.isExcluded(context.row) || !context.isConnected(context.row))
        return false;

    if (context.ensureRowSelected)
        context.ensureRowSelected(context.row);

    const auto serial = context.serialAt(context.row);
    const auto sensorType = context.sensorTypeAt(context.row);
    if (!serial.has_value() || !sensorType.has_value())
        return false;

    ContextMenuCoordinator::CalibrationContext menuContext;
    menuContext.row = context.row;
    menuContext.pollBaseAddress = context.pollBaseAddress;
    menuContext.table = context.table;
    menuContext.pos = context.pos;
    menuContext.serial = *serial;
    menuContext.sensorType = *sensorType;
    menuContext.currentGasMix = context.currentGasMix;
    menuContext.gasMix2Value = context.gasMix2Value;
    menuContext.gasMix3Value = context.gasMix3Value;
    menuContext.coSensorTypeFlag = context.coSensorTypeFlag;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.onCalibrateCurrentPgs = context.onCalibrateCurrentPgs;
    menuContext.onResetCalibration = context.onResetCalibration;
    menuContext.onShowSystemInfo = context.onShowSystemInfo;
    menuContext.onResetDevice = context.onResetDevice;
    menuContext.onEnsureRowSelected = context.ensureRowSelected;
    menuCoordinator.HandleCalibrationMenu(menuContext, context.parent);
    return true;
}
} // namespace app::ui::controllers
