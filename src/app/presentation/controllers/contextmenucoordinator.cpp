#include "app/presentation/controllers/contextmenucoordinator.h"

#include "app/presentation/presenters/devicecontextmenupresenter.h"

namespace app::ui::controllers
{
void ContextMenuCoordinator::HandleWorkMenu(const WorkContext& context, QWidget* parent) const
{
    if (context.table == nullptr)
        return;

    app::ui::presenters::DeviceContextMenuPresenter::WorkMenuContext menuContext;
    menuContext.serial = context.serial;
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;

    const auto action = app::ui::presenters::DeviceContextMenuPresenter::ShowWorkMenu(
        parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return;

    const uint addr = static_cast<uint>(context.row + context.pollBaseAddress);
    switch (*action)
    {
    case app::ui::presenters::DeviceContextMenuPresenter::WorkAction::ShowTempCompChart:
        if (context.onShowTempCompChart)
            context.onShowTempCompChart(context.row);
        break;
    case app::ui::presenters::DeviceContextMenuPresenter::WorkAction::ShowSystemInfo:
        if (context.onShowSystemInfo)
            context.onShowSystemInfo(context.row);
        break;
    case app::ui::presenters::DeviceContextMenuPresenter::WorkAction::ResetDevice:
        if (context.onResetDevice)
            context.onResetDevice(addr);
        break;
    }
}

void ContextMenuCoordinator::HandleCalibrationMenu(const CalibrationContext& context, QWidget* parent) const
{
    if (context.table == nullptr)
        return;
    if (context.onEnsureRowSelected)
        context.onEnsureRowSelected(context.row);

    app::ui::presenters::DeviceContextMenuPresenter::CalibrationMenuContext menuContext;
    menuContext.serial = context.serial;
    menuContext.pgsNumber = resolvePgsNumber(context);
    menuContext.showCalibrateByPgs = shouldShowCalibrateByPgs(context);
    menuContext.canShowSystemInfo = context.canShowSystemInfo;

    const auto action = app::ui::presenters::DeviceContextMenuPresenter::ShowCalibrationMenu(
        parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return;

    const uint addr = static_cast<uint>(context.row + context.pollBaseAddress);
    switch (*action)
    {
    case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::CalibrateCurrentPgs:
        if (context.onCalibrateCurrentPgs)
            context.onCalibrateCurrentPgs();
        break;
    case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetCalibration:
        if (context.onResetCalibration)
            context.onResetCalibration(addr);
        break;
    case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ShowSystemInfo:
        if (context.onShowSystemInfo)
            context.onShowSystemInfo(context.row);
        break;
    case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetDevice:
        if (context.onResetDevice)
            context.onResetDevice(addr);
        break;
    }
}

int ContextMenuCoordinator::resolvePgsNumber(const CalibrationContext& context) const
{
    if (context.currentGasMix == context.gasMix2Value)
        return 2;
    if (context.currentGasMix == context.gasMix3Value)
        return 3;
    return 1;
}

bool ContextMenuCoordinator::shouldShowCalibrateByPgs(const CalibrationContext& context) const
{
    return !(context.sensorType == context.coSensorTypeFlag && context.currentGasMix == context.gasMix3Value);
}
} // namespace app::ui::controllers
