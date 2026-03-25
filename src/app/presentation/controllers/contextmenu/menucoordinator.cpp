#include "app/presentation/controllers/contextmenu/menucoordinator.h"

#include "app/presentation/presenters/devicecontextmenupresenter.h"

namespace app::presentation::controllers
{
void MenuCoordinator::HandleWork(const WorkContext& context, QWidget* parent) const
{
    if (context.table == nullptr)
        return;

    app::presentation::presenters::DeviceContextMenuPresenter::WorkMenuContext menuContext;
    menuContext.serial = context.serial;
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;

    const auto action = app::presentation::presenters::DeviceContextMenuPresenter::ShowWorkMenu(
        parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return;

    const uint addr = static_cast<uint>(context.row + context.pollBaseAddress);
    switch (*action)
    {
    case app::presentation::presenters::DeviceContextMenuPresenter::WorkAction::ShowTempCompChart:
        if (context.onShowTempCompChart)
            context.onShowTempCompChart(context.row);
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::WorkAction::ShowSystemInfo:
        if (context.onShowSystemInfo)
            context.onShowSystemInfo(context.row);
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::WorkAction::ResetDevice:
        if (context.onResetDevice)
            context.onResetDevice(addr);
        break;
    }
}

void MenuCoordinator::HandleCalibration(const CalibrationContext& context, QWidget* parent) const
{
    if (context.table == nullptr)
        return;
    if (context.onEnsureRowSelected)
        context.onEnsureRowSelected(context.row);

    app::presentation::presenters::DeviceContextMenuPresenter::CalibrationMenuContext menuContext;
    menuContext.serial = context.serial;
    menuContext.pgsNumber = resolvePgsNumber(context);
    menuContext.showCalibrateByPgs = shouldShowCalibrateByPgs(context);
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;

    const auto action = app::presentation::presenters::DeviceContextMenuPresenter::ShowCalibrationMenu(
        parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return;

    const uint addr = static_cast<uint>(context.row + context.pollBaseAddress);
    switch (*action)
    {
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::ShowTempCompChart:
        if (context.onShowTempCompChart)
            context.onShowTempCompChart(context.row);
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::CalibrateCurrentPgs:
        if (context.onCalibrateCurrentPgs)
            context.onCalibrateCurrentPgs();
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetCalibration:
        if (context.onResetCalibration)
            context.onResetCalibration(addr);
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::ShowSystemInfo:
        if (context.onShowSystemInfo)
            context.onShowSystemInfo(context.row);
        break;
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetDevice:
        if (context.onResetDevice)
            context.onResetDevice(addr);
        break;
    }
}

int MenuCoordinator::resolvePgsNumber(const CalibrationContext& context) const
{
    if (context.currentGasMix == context.gasMix2Value)
        return 2;
    if (context.currentGasMix == context.gasMix3Value)
        return 3;
    return 1;
}

bool MenuCoordinator::shouldShowCalibrateByPgs(const CalibrationContext& context) const
{
    return !(context.sensorType == context.coSensorTypeFlag && context.currentGasMix == context.gasMix3Value);
}
} // namespace app::presentation::controllers


