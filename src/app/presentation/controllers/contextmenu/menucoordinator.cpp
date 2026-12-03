#include "app/presentation/controllers/contextmenu/menucoordinator.h"

#include "app/presentation/presenters/devicecontextmenupresenter.h"

namespace app::presentation::controllers
{
std::optional<uint> MenuCoordinator::ResolveSerial(const WorkContext& context)
{
    if (!context.serialAt)
        return std::nullopt;
    return context.serialAt(context.row);
}

std::optional<uint> MenuCoordinator::ResolveSerial(const CalibrationContext& context)
{
    if (!context.serialAt)
        return std::nullopt;
    return context.serialAt(context.row);
}

std::optional<int> MenuCoordinator::ResolveSensorType(const CalibrationContext& context)
{
    if (!context.sensorTypeAt)
        return std::nullopt;
    return context.sensorTypeAt(context.row);
}

bool MenuCoordinator::HandleWork(const WorkContext& context) const
{
    if (context.table == nullptr || context.parent == nullptr)
        return false;

    app::presentation::presenters::DeviceContextMenuPresenter::WorkMenuContext menuContext;
    if (context.row >= 0 && context.isExcluded && context.isConnected &&
        !context.isExcluded(context.row) && context.isConnected(context.row))
        menuContext.serial = ResolveSerial(context);
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.showDiscovery = bool(context.onDiscovery);

    const auto action = app::presentation::presenters::DeviceContextMenuPresenter::ShowWorkMenu(
        context.parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return false;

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
    case app::presentation::presenters::DeviceContextMenuPresenter::WorkAction::StartDiscovery:
        context.onDiscovery();
        break;
    }
    return true;
}

bool MenuCoordinator::HandleCalibration(const CalibrationContext& context) const
{
    if (context.table == nullptr || context.parent == nullptr)
        return false;

    app::presentation::presenters::DeviceContextMenuPresenter::CalibrationMenuContext menuContext;
    if (context.row >= 0 && context.isExcluded && context.isConnected &&
        !context.isExcluded(context.row) && context.isConnected(context.row))
    {
        if (context.onEnsureRowSelected)
            context.onEnsureRowSelected(context.row);
        if (ResolveSensorType(context))
            menuContext.serial = ResolveSerial(context);
    }
    menuContext.pgsNumber = ResolvePgsNumber(context);
    menuContext.showCalibrateByPgs = menuContext.serial && ShouldShowCalibrateByPgs(context);
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.showDiscovery = bool(context.onDiscovery);

    const auto action = app::presentation::presenters::DeviceContextMenuPresenter::ShowCalibrationMenu(
        context.parent, context.table, context.pos, menuContext);
    if (!action.has_value())
        return false;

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
    case app::presentation::presenters::DeviceContextMenuPresenter::CalibrationAction::StartDiscovery:
        context.onDiscovery();
        break;
    }
    return true;
}

int MenuCoordinator::ResolvePgsNumber(const CalibrationContext& context) const
{
    if (context.currentGasMix == context.gasMix2Value)
        return 2;
    if (context.currentGasMix == context.gasMix3Value)
        return 3;
    return 1;
}

bool MenuCoordinator::ShouldShowCalibrateByPgs(const CalibrationContext& context) const
{
    const auto sensorType = ResolveSensorType(context);
    if (!sensorType.has_value())
        return false;
    return !(*sensorType == context.coSensorTypeFlag && context.currentGasMix == context.gasMix3Value);
}
} // namespace app::presentation::controllers
