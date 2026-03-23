#include "app/features/pollingtabsfeature.h"

#include "app/ui/trend/trendwindow.h"

#include <QItemSelectionModel>
#include <QTableWidget>

namespace app::features
{
void PollingTabsFeature::ShowWorkContextMenu(const ShowWorkMenuContext& context)
{
    app::presentation::controllers::WorkMenuController::Context controllerContext;
    controllerContext.row = context.row;
    controllerContext.pollBaseAddress = context.pollBaseAddress;
    controllerContext.table = context.table;
    controllerContext.pos = context.pos;
    controllerContext.parent = context.parent;
    controllerContext.canShowTempCompChart = context.canShowTempCompChart;
    controllerContext.canShowSystemInfo = context.canShowSystemInfo;
    controllerContext.isExcluded = context.isExcluded;
    controllerContext.isConnected = context.isConnected;
    controllerContext.serialAt = context.serialAt;
    controllerContext.onShowTempCompChart = context.onShowTempCompChart;
    controllerContext.onShowSystemInfo = [this, context](int targetRow) {
        app::features::devicewindows::DeviceWindowsFeature::ShowSystemInfoContext showContext{};
        showContext.hasAccess = context.canShowSystemInfo;
        showContext.row = targetRow;
        showContext.workDeviceCount = context.workDeviceCount;
        showContext.baseAddr = context.pollBaseAddress;
        showContext.allowResetCalibration = context.allowResetCalibration;
        showContext.allowResetCounters = context.allowResetCounters;
        showContext.allowResetLifetime = context.allowResetLifetime;
        showContext.parent = context.parent;
        showContext.dataAt = context.dataAt;
        showContext.capabilitiesAt = context.capabilitiesAt;
        showContext.protocolNameAt = context.protocolNameAt;
        showContext.onAction = context.onSystemInfoAction;
        deviceWindowsFeature_.ShowSystemInfoForRow(showContext);
    };
    controllerContext.onResetDevice = context.onResetDevice;
    workMenuController_.Handle(controllerContext);
}

void PollingTabsFeature::ShowCalibrationContextMenu(const ShowCalibrationMenuContext& context)
{
    app::presentation::controllers::CalibrationMenuController::Context controllerContext;
    controllerContext.row = context.row;
    controllerContext.pollBaseAddress = context.pollBaseAddress;
    controllerContext.currentGasMix = context.currentGasMix;
    controllerContext.gasMix2Value = context.gasMix2Value;
    controllerContext.gasMix3Value = context.gasMix3Value;
    controllerContext.coSensorTypeFlag = context.coSensorTypeFlag;
    controllerContext.table = context.table;
    controllerContext.pos = context.pos;
    controllerContext.parent = context.parent;
    controllerContext.canShowSystemInfo = context.canShowSystemInfo;
    controllerContext.isExcluded = context.isExcluded;
    controllerContext.isConnected = context.isConnected;
    controllerContext.ensureRowSelected = [table = context.table](int targetRow) {
        if (table == nullptr || table->selectionModel() == nullptr)
            return;
        if (!table->selectionModel()->isRowSelected(targetRow, QModelIndex()))
        {
            table->clearSelection();
            table->selectRow(targetRow);
        }
    };
    controllerContext.serialAt = context.serialAt;
    controllerContext.sensorTypeAt = context.sensorTypeAt;
    controllerContext.onCalibrateCurrentPgs = context.onCalibrateCurrentPgs;
    controllerContext.onResetCalibration = context.onResetCalibration;
    controllerContext.onShowSystemInfo = [this, context](int targetRow) {
        app::features::devicewindows::DeviceWindowsFeature::ShowSystemInfoContext showContext{};
        showContext.hasAccess = context.canShowSystemInfo;
        showContext.row = targetRow;
        showContext.workDeviceCount = context.workDeviceCount;
        showContext.baseAddr = context.pollBaseAddress;
        showContext.allowResetCalibration = context.allowResetCalibration;
        showContext.allowResetCounters = context.allowResetCounters;
        showContext.allowResetLifetime = context.allowResetLifetime;
        showContext.parent = context.parent;
        showContext.dataAt = context.dataAt;
        showContext.capabilitiesAt = context.capabilitiesAt;
        showContext.protocolNameAt = context.protocolNameAt;
        showContext.onAction = context.onSystemInfoAction;
        deviceWindowsFeature_.ShowSystemInfoForRow(showContext);
    };
    controllerContext.onResetDevice = context.onResetDevice;
    calibrationMenuController_.Handle(controllerContext);
}

void PollingTabsFeature::OpenTrendWindowForRow(const OpenTrendWindowContext& context)
{
    if (context.row < 0 || context.row >= context.workDeviceCount)
        return;

    const int absoluteAddr = context.pollBaseAddress + context.row;
    int sensorType = FLAG_CH4_TYPE;
    auto current = context.resultAt == nullptr ? nullptr : context.resultAt(context.row);
    if (current != nullptr)
        sensorType = current->Type.SensorType;

    auto* window = deviceWindowsFeature_.EnsureTrendWindow(absoluteAddr, sensorType);
    if (current != nullptr)
        window->SetDeviceSerial(current->Snum);

    window->show();
    window->raise();
    window->activateWindow();
}

void PollingTabsFeature::ShowTempCompChart(const app::ui::services::TempCompChartService::Context& context)
{
    tempCompChartService_.ShowFromContext(context);
}

void PollingTabsFeature::AppendTrendSample(const AppendTrendSampleContext& context)
{
    if (context.data == nullptr)
        return;

    if (auto* window = deviceWindowsFeature_.TrendWindowAt(context.absoluteAddr); window != nullptr)
    {
        window->SetDeviceSerial(context.data->Snum);
        window->AppendSample(static_cast<double>(context.data->C),
                             static_cast<double>(context.data->U.toFloat()),
                             context.data->Type.SensorType,
                             context.data->iFlags.raw());
    }

    deviceWindowsFeature_.UpdateSystemInfoWindow(
        context.absoluteAddr,
        *context.data,
        context.capabilities,
        context.protocolName);

    app::ui::services::TempCompChartService::Context chartContext;
    chartContext.parent = context.parent;
    chartContext.absoluteAddr = context.absoluteAddr;
    chartContext.portOpen = context.portOpen;
    chartContext.connected = true;
    chartContext.data = context.data;
    chartContext.capabilities = context.capabilities;
    chartContext.createIfMissing = false;
    tempCompChartService_.ShowFromContext(chartContext);
}

void PollingTabsFeature::SyncSystemInfoPermissions(
    const app::features::devicewindows::DeviceWindowsFeature::SyncSystemInfoPermissionsContext& context)
{
    deviceWindowsFeature_.SyncSystemInfoPermissions(context);
}

void PollingTabsFeature::ClearSystemInfoWindow(int absoluteAddr)
{
    deviceWindowsFeature_.ClearSystemInfoWindow(absoluteAddr);
}

void PollingTabsFeature::CloseAllWindows()
{
    deviceWindowsFeature_.CloseAll();
}
} // namespace app::features
