#include "app/orchestration/pollingdeviceactions.h"

#include "app/core/accesskeys.h"
#include "app/orchestration/devicesessionmanager.h"

namespace app::orchestration
{
void PollingDeviceActions::ShowWorkContextMenu(const WorkContextMenuArgs& args)
{
    if (args.excludedRows == nullptr || args.deviceSessionManager == nullptr)
        return;

    const auto systemInfoActionHandler = pollingTabsFeature_.MakeSystemInfoActionHandler({
        args.activePollingRowForAbsoluteAddr,
        args.emitDataSent,
        args.hasAccess,
        [manager = args.deviceSessionManager](int index) { return manager->ResultAt(index); },
        args.enqueueLoading,
        args.parent
    });

    pollingTabsFeature_.ShowWorkContextMenu({
        args.row,
        args.pollBaseAddress,
        args.workDeviceCount,
        args.table,
        args.pos,
        args.parent,
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kTempComp),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSystemInfo),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kCalibration),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSensorResource),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSensorResource),
        [excluded = args.excludedRows](int index) { return excluded->contains(index); },
        [manager = args.deviceSessionManager](int index) { return manager->StateAt(index).Connected; },
        [manager = args.deviceSessionManager](int index) -> std::optional<uint> {
            auto data = manager->ResultAt(index);
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [manager = args.deviceSessionManager](int index) { return manager->ResultAt(index); },
        [manager = args.deviceSessionManager](int index) { return manager->CapabilitiesAt(index); },
        [manager = args.deviceSessionManager](int index) { return manager->ProtocolNameAt(index); },
        [this, manager = args.deviceSessionManager, baseAddr = args.pollBaseAddress, parent = args.parent](int targetRow) {
            ShowTemperatureCompensationChart(*manager, baseAddr, parent, targetRow);
        },
        systemInfoActionHandler,
        args.onResetDevice,
        args.onDiscovery
    });
}

void PollingDeviceActions::ShowCalibrationContextMenu(const CalibrationContextMenuArgs& args)
{
    if (args.excludedRows == nullptr || args.deviceSessionManager == nullptr)
        return;

    const auto systemInfoActionHandler = pollingTabsFeature_.MakeSystemInfoActionHandler({
        args.activePollingRowForAbsoluteAddr,
        args.emitDataSent,
        args.hasAccess,
        [manager = args.deviceSessionManager](int index) { return manager->ResultAt(index); },
        args.enqueueLoading,
        args.parent
    });

    pollingTabsFeature_.ShowCalibrationContextMenu({
        args.row,
        args.pollBaseAddress,
        args.workDeviceCount,
        args.currentGasMix,
        args.gasMix2Value,
        args.gasMix3Value,
        args.coSensorTypeFlag,
        args.table,
        args.pos,
        args.parent,
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kTempComp),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSystemInfo),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kCalibration),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSensorResource),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSensorResource),
        [excluded = args.excludedRows](int index) { return excluded->contains(index); },
        [manager = args.deviceSessionManager](int index) { return manager->StateAt(index).Connected; },
        [manager = args.deviceSessionManager](int index) -> std::optional<uint> {
            auto data = manager->ResultAt(index);
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [manager = args.deviceSessionManager](int index) { return manager->ResultAt(index); },
        [manager = args.deviceSessionManager](int index) { return manager->CapabilitiesAt(index); },
        [manager = args.deviceSessionManager](int index) { return manager->ProtocolNameAt(index); },
        [manager = args.deviceSessionManager](int index) -> std::optional<int> {
            auto data = manager->ResultAt(index);
            if (data == nullptr)
                return std::nullopt;
            return static_cast<int>(data->Type.SensorType);
        },
        [this, manager = args.deviceSessionManager, baseAddr = args.pollBaseAddress, parent = args.parent](int targetRow) {
            ShowTemperatureCompensationChart(*manager, baseAddr, parent, targetRow);
        },
        args.onCalibrateCurrentPgs,
        systemInfoActionHandler,
        args.onResetCalibration,
        args.onResetDevice,
        args.onDiscovery
    });
}

void PollingDeviceActions::ShowTemperatureCompensationChart(
    DeviceSessionManager& manager, int baseAddr, QWidget* parent, int row)
{
    if (row < 0 || row >= manager.SessionCount())
        return;

    app::ui::services::TempCompChartService::Context chartContext;
    chartContext.parent = parent;
    chartContext.absoluteAddr = baseAddr + row;
    chartContext.portOpen = manager.IsPortOpen();
    chartContext.connected = manager.StateAt(row).Connected;

    auto data = manager.ResultAt(row);
    chartContext.data = data.get();
    chartContext.capabilities = manager.CapabilitiesAt(row);
    chartContext.createIfMissing = true;
    pollingTabsFeature_.ShowTempCompChart(chartContext);
}
} // namespace app::orchestration
