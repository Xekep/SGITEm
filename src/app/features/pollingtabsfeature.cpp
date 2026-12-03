#include "app/features/pollingtabsfeature.h"

#include "app/core/accesskeys.h"
#include "app/ui/trend/trendwindow.h"

#include <QItemSelectionModel>
#include <QMessageBox>
#include <QTableWidget>
#include "app/core/utf8text.h"

namespace app::features
{
namespace
{
} // namespace

void PollingTabsFeature::ShowWorkContextMenu(const ShowWorkMenuContext& context)
{
    app::presentation::controllers::MenuCoordinator::WorkContext menuContext;
    menuContext.row = context.row;
    menuContext.pollBaseAddress = context.pollBaseAddress;
    menuContext.table = context.table;
    menuContext.pos = context.pos;
    menuContext.parent = context.parent;
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.isExcluded = context.isExcluded;
    menuContext.isConnected = context.isConnected;
    menuContext.serialAt = context.serialAt;
    menuContext.onShowTempCompChart = context.onShowTempCompChart;
    menuContext.onShowSystemInfo = [this, context](int targetRow) {
        app::features::devicewindows::DeviceWindowsFeature::ShowSystemInfoContext showContext{};
        showContext.hasAccess = context.canShowSystemInfo;
        showContext.row = targetRow;
        showContext.workDeviceCount = context.workDeviceCount;
        showContext.baseAddr = context.pollBaseAddress;
        showContext.allowResetCalibration = context.allowResetCalibration;
        showContext.allowResetCounters = context.allowResetCounters;
        showContext.allowResetSensorResource = context.allowResetSensorResource;
        showContext.parent = context.parent;
        showContext.dataAt = context.dataAt;
        showContext.capabilitiesAt = context.capabilitiesAt;
        showContext.protocolNameAt = context.protocolNameAt;
        showContext.onAction = context.onSystemInfoAction;
        deviceWindowsFeature_.ShowSystemInfoForRow(showContext);
    };
    menuContext.onResetDevice = context.onResetDevice;
    menuContext.onDiscovery = context.onDiscovery;
    menuCoordinator_.HandleWork(menuContext);
}

void PollingTabsFeature::ShowCalibrationContextMenu(const ShowCalibrationMenuContext& context)
{
    app::presentation::controllers::MenuCoordinator::CalibrationContext menuContext;
    menuContext.row = context.row;
    menuContext.pollBaseAddress = context.pollBaseAddress;
    menuContext.currentGasMix = context.currentGasMix;
    menuContext.gasMix2Value = context.gasMix2Value;
    menuContext.gasMix3Value = context.gasMix3Value;
    menuContext.coSensorTypeFlag = context.coSensorTypeFlag;
    menuContext.table = context.table;
    menuContext.pos = context.pos;
    menuContext.parent = context.parent;
    menuContext.canShowTempCompChart = context.canShowTempCompChart;
    menuContext.canShowSystemInfo = context.canShowSystemInfo;
    menuContext.isExcluded = context.isExcluded;
    menuContext.isConnected = context.isConnected;
    menuContext.onEnsureRowSelected = [table = context.table](int targetRow) {
        if (table == nullptr || table->selectionModel() == nullptr)
            return;
        if (!table->selectionModel()->isRowSelected(targetRow, QModelIndex()))
        {
            table->clearSelection();
            table->selectRow(targetRow);
        }
    };
    menuContext.serialAt = context.serialAt;
    menuContext.sensorTypeAt = context.sensorTypeAt;
    menuContext.onShowTempCompChart = context.onShowTempCompChart;
    menuContext.onCalibrateCurrentPgs = context.onCalibrateCurrentPgs;
    menuContext.onResetCalibration = context.onResetCalibration;
    menuContext.onShowSystemInfo = [this, context](int targetRow) {
        app::features::devicewindows::DeviceWindowsFeature::ShowSystemInfoContext showContext{};
        showContext.hasAccess = context.canShowSystemInfo;
        showContext.row = targetRow;
        showContext.workDeviceCount = context.workDeviceCount;
        showContext.baseAddr = context.pollBaseAddress;
        showContext.allowResetCalibration = context.allowResetCalibration;
        showContext.allowResetCounters = context.allowResetCounters;
        showContext.allowResetSensorResource = context.allowResetSensorResource;
        showContext.parent = context.parent;
        showContext.dataAt = context.dataAt;
        showContext.capabilitiesAt = context.capabilitiesAt;
        showContext.protocolNameAt = context.protocolNameAt;
        showContext.onAction = context.onSystemInfoAction;
        deviceWindowsFeature_.ShowSystemInfoForRow(showContext);
    };
    menuContext.onResetDevice = context.onResetDevice;
    menuContext.onDiscovery = context.onDiscovery;
    menuCoordinator_.HandleCalibration(menuContext);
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
        app::ui::trend::TrendInputSample inputSample;
        inputSample.time = QDateTime::currentDateTime();
        inputSample.primaryValue = static_cast<double>(context.data->C);
        inputSample.secondaryValue = static_cast<double>(context.data->U.toFloat());
        inputSample.sampleKind = context.data->Type.SensorType;
        inputSample.stateFlags = context.data->iFlags.raw();
        window->AppendSample(inputSample);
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

app::features::devicewindows::DeviceWindowsFeature::SystemInfoActionHandler
PollingTabsFeature::MakeSystemInfoActionHandler(const SystemInfoActionHandlerContext& context) const
{
    return [context](int requestedAbsoluteAddr,
                     app::ui::systeminfo::SystemInfoWindow::ContextAction action,
                     QWidget* dialogParent) {
        const auto row = context.activePollingRowForAbsoluteAddr == nullptr
            ? std::optional<int>()
            : context.activePollingRowForAbsoluteAddr(requestedAbsoluteAddr);
        if (!row.has_value())
        {
            if (context.emitDataSent)
            {
                context.emitDataSent(
                    0,
                    app::core::utf8::u8s(u8"Окно системной информации открыто для датчика вне текущего диапазона опроса"),
                    false);
            }
            return;
        }

        const int index = *row;
        const app::workflow::RangeSessionTarget target{
            app::workflow::SessionIndex{index}, app::workflow::DeviceAddress{requestedAbsoluteAddr}};
        QWidget* parentWindow = dialogParent != nullptr ? dialogParent : context.fallbackParent;
        const auto askConfirm = [parentWindow](const QString& text) {
            return QMessageBox::question(parentWindow, nullptr, text, QMessageBox::Ok, QMessageBox::Cancel) ==
                   QMessageBox::Ok;
        };

        auto currentData = context.dataAt == nullptr ? nullptr : context.dataAt(index);
        const uint serial = currentData != nullptr ? currentData->Snum : 0;
        const QString deviceLabel = serial != 0
            ? QString(app::core::utf8::u8s(u8"прибора № %1 (SN %2)")).arg(requestedAbsoluteAddr).arg(serial)
            : QString(app::core::utf8::u8s(u8"прибора № %1")).arg(requestedAbsoluteAddr);

        if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCalibration)
        {
            if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kCalibration))
                return;
            if (!askConfirm(app::core::utf8::u8s(u8"Сбросить градуировку ") + deviceLabel + "?"))
                return;
            if (context.enqueueLoading)
                context.enqueueLoading(app::workflow::Mode::ResetCalibration, target);
        }
        else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCounters)
        {
            if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kSensorResource))
                return;
            if (!askConfirm(app::core::utf8::u8s(u8"Сбросить счетчики ") + deviceLabel + "?"))
                return;
            if (context.enqueueLoading)
                context.enqueueLoading(app::workflow::Mode::ResetCounters, target);
        }
        else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetSensorResource)
        {
            if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kSensorResource))
                return;
            if (!askConfirm(app::core::utf8::u8s(u8"Сбросить ресурс сенсора ") + deviceLabel + "?"))
                return;
            if (context.enqueueLoading)
                context.enqueueLoading(app::workflow::Mode::ResetTempData, target);
        }
    };
}
} // namespace app::features

