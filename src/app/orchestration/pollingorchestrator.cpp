#include "app/orchestration/pollingorchestrator.h"

#include "app/core/accesskeys.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QTableWidget>
#include <QTimer>

#include "app/orchestration/devicesessionmanager.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/operationqueuepresenter.h"
#include "workflow/workflowcontroller.h"

namespace
{
QString trMain(const char* sourceText)
{
    return QCoreApplication::translate("MainWindow", sourceText);
}
} // namespace

namespace app::orchestration
{
void PollingOrchestrator::HandleTabChanged(const TabChangeArgs& args, int& lastTabIndex)
{
    if (args.workflow == nullptr ||
        args.deviceSessionManager == nullptr ||
        args.pollDriverFeature == nullptr ||
        args.excludedRows == nullptr)
    {
        return;
    }

    const int previousTabIndex = lastTabIndex;

    app::presentation::controllers::TabFlowCoordinator::Context context{
        args.newTabIndex,
        lastTabIndex,
        args.workTabIndex,
        args.calibrationTabIndex,
        args.dedicatedSessionIndex,
        args.pollDriverTickMs,
        args.workflow->pollIndex,
        [manager = args.deviceSessionManager](int sessionIndex) {
            if (sessionIndex >= 0 && sessionIndex < manager->SessionCount())
                manager->DisconnectAt(sessionIndex);
        },
        [workTable = args.workTable, calibrationTable = args.calibrationTable, workTabIndex = args.workTabIndex,
         calibrationTabIndex = args.calibrationTabIndex](int tabIndex) -> QTableWidget* {
            if (tabIndex == workTabIndex)
                return workTable;
            if (tabIndex == calibrationTabIndex)
                return calibrationTable;
            return nullptr;
        },
        args.resetTableHeader,
        [this]() { pollCadenceController_.Reset(); },
        [workflow = args.workflow]() { workflow->currentMode = app::workflow::Mode::SendRequestData; },
        [pollTimer = args.pollTimer](int intervalMs) {
            if (pollTimer != nullptr)
                pollTimer->start(intervalMs);
        },
        [this,
         previousTabIndex,
         args]() {
            if (previousTabIndex == args.settingsTabIndex)
            {
                args.workflow->resetWaitConnectState();
                args.deviceSessionManager->DisconnectPollingSessions(args.dedicatedSessionIndex);
            }

            pollingVisualsFeature_.MarkRowsStaleForActiveRange(
                args.activeDeviceCount,
                *args.excludedRows,
                [this, workTable = args.workTable, calibrationTable = args.calibrationTable](int row) {
                    return pollingVisualsFeature_.HasVisibleData(row, workTable, calibrationTable);
                });

            if (args.redrawAllPollingTables)
                args.redrawAllPollingTables();

            if (args.refreshSignalCellsForCurrentRange)
                args.refreshSignalCellsForCurrentRange();

            const qint64 idleWaitMs =
                (previousTabIndex == args.settingsTabIndex) ? args.settingsToPollingIdleWaitMs
                                                            : args.pollingTabEntryIdleWaitMs;
            args.pollDriverFeature->MarkPollingTabEntered(
                args.newTabIndex,
                args.pollBaseAddress,
                args.activeDeviceCount,
                QDateTime::currentMSecsSinceEpoch(),
                idleWaitMs);
        },
        [this, args](int tabIndex, QTableWidget* table) {
            args.workflow->state.connectProbeBudget = 0;
            args.workflow->state.transientNoReplyBudget = 0;
            pollingSignalFeature_.ResetScheduling();
            if (args.redrawPollingRows)
                args.redrawPollingRows(table);
            if (args.syncExcludedRowInteractivity)
                args.syncExcludedRowInteractivity();
            if (args.applyPolledDeviceCountToTables)
                args.applyPolledDeviceCountToTables();
            if (tabIndex == args.calibrationTabIndex && args.refreshCalibrationSelection)
                args.refreshCalibrationSelection();
            if (args.updateAddressControlPanel)
                args.updateAddressControlPanel();
            if (args.refreshActionButtonsState)
                args.refreshActionButtonsState();
        },
        [args](int) {
            if (args.updateAddressControlPanel)
                args.updateAddressControlPanel();
            if (args.refreshActionButtonsState)
                args.refreshActionButtonsState();
        }
    };

    tabFlowCoordinator_.HandleTabChanged(context);
}

void PollingOrchestrator::TickActiveRange(const ActiveRangeArgs& args)
{
    if (args.workflow == nullptr ||
        args.deviceSessionManager == nullptr ||
        args.operationQueue == nullptr ||
        args.operationQueuePresenter == nullptr ||
        args.statusBarCoordinator == nullptr ||
        args.excludedRows == nullptr)
    {
        return;
    }

    auto& workflow = *args.workflow;
    auto& deviceSessionManager = *args.deviceSessionManager;
    auto& operationQueue = *args.operationQueue;
    auto& operationQueuePresenter = *args.operationQueuePresenter;
    auto& statusBarCoordinator = *args.statusBarCoordinator;
    auto& excludedRows = *args.excludedRows;

    const int activeMaxIndex = args.activeDeviceCount - 1;
    workflow.normalizePollIndex(activeMaxIndex);

    QTableWidget* activeTable =
        args.tabIndex == args.workModeTabIndex ? args.workTable : args.calibrationTable;

    app::presentation::polling::PollEngineController::RangeContext rangeContext{
        args.portOpen,
        true,
        workflow,
        operationQueue,
        operationQueuePresenter,
        pollCadenceController_,
        [this,
         &workflow,
         &deviceSessionManager,
         &statusBarCoordinator,
         &excludedRows,
         &args,
         activeMaxIndex,
         activeTable]() {
            const int baseAddr = args.pollBaseAddress;
            const int activeDeviceCount = args.activeDeviceCount;

            pollingSignalFeature_.ResetForNonPolledAddrs(baseAddr, activeDeviceCount, excludedRows);

            app::presentation::polling::PollPresenter::Context context{
                workflow,
                pollCadenceController_,
                excludedRows,
                activeDeviceCount,
                activeMaxIndex,
                baseAddr,
                args.legacyFallbackEnabled,
                [&deviceSessionManager](int index) { return deviceSessionManager.StateAt(index); },
                [&deviceSessionManager, baseAddr](int index) {
                    const int absoluteAddr = baseAddr + index;
                    if (absoluteAddr < 0 || absoluteAddr > 255)
                        return;

                    deviceSessionManager.ConnectAt(index, absoluteAddr);
                },
                [&deviceSessionManager](int index) { deviceSessionManager.RequestDataAt(index); },
                [&deviceSessionManager](int index) { return deviceSessionManager.ResultAt(index); },
                [&deviceSessionManager](int index) { return deviceSessionManager.CapabilitiesAt(index); },
                [&deviceSessionManager](int index) { return deviceSessionManager.IsDeprecatedProtocolAt(index); },
                [refresh = args.refreshActionButtons]() {
                    if (refresh)
                        refresh();
                },
                [this, &statusBarCoordinator]() {
                    pollingStatusFeature_.SetPollingIdle(statusBarCoordinator, trMain("Опрос: ожидание"));
                    pollingStatusFeature_.SetResponseNA();
                },
                [this, &excludedRows, &deviceSessionManager](int index) {
                    return pollingVisualsFeature_.CurrentState(
                               index,
                               excludedRows,
                               [&deviceSessionManager](int row) {
                                   return row >= 0 &&
                                          row < deviceSessionManager.SessionCount() &&
                                          deviceSessionManager.StateAt(row).Connected;
                               },
                               [&deviceSessionManager](int row) {
                                   return row >= 0 &&
                                          row < deviceSessionManager.SessionCount() &&
                                          deviceSessionManager.IsDeprecatedProtocolAt(row);
                               })
                        .stale;
                },
                [this, &excludedRows, baseAddr, activeDeviceCount](int index) {
                    return pollingSignalFeature_.ShouldDeferInRange(
                        baseAddr + index,
                        baseAddr,
                        activeDeviceCount,
                        excludedRows);
                },
                [this, baseAddr](int index) { pollingSignalFeature_.ConsumeDeferred(baseAddr + index); },
                [this, baseAddr, activeTable, redraw = args.redrawPollingRows](int index) {
                    pollingSignalFeature_.OnScheduled(baseAddr + index);
                    if (redraw)
                        redraw(activeTable);
                },
                [this, &statusBarCoordinator](int absoluteAddr) {
                    pollingStatusFeature_.SetPollingExchangePending(
                        statusBarCoordinator,
                        absoluteAddr,
                        "connect");
                },
                [this, &statusBarCoordinator](int absoluteAddr) {
                    pollingSignalFeature_.RecordRequestIssued(absoluteAddr);
                    pollingStatusFeature_.SetPollingExchangePending(
                        statusBarCoordinator,
                        absoluteAddr,
                        "request");
                },
                [this,
                 &deviceSessionManager,
                 &excludedRows,
                 &statusBarCoordinator,
                 &args,
                 activeTable,
                 activeDeviceCount,
                 baseAddr](int index,
                           const protocol::model::SgitemData& data,
                           const device::DeviceCapabilities& capabilities,
                           bool deprecated) {
                    const QString protocolName =
                        (index >= 0 && index < deviceSessionManager.SessionCount())
                            ? deviceSessionManager.ProtocolNameAt(index)
                            : QStringLiteral("UNKNOWN");

                    pollingResponseOrchestrator_.HandleSuccess({
                        args.tabIndex,
                        args.workModeTabIndex,
                        args.calibrationTabIndex,
                        baseAddr,
                        index,
                        activeDeviceCount,
                        args.hasTempCompAccess,
                        args.tempCompTableValid,
                        deprecated,
                        args.portOpen,
                        args.parent,
                        activeTable,
                        args.workTable,
                        args.calibrationTable,
                        protocolName,
                        data,
                        capabilities,
                        &excludedRows,
                        &statusBarCoordinator,
                        args.cachePollingRowState
                    });
                },
                [this,
                 &excludedRows,
                 &statusBarCoordinator,
                 &args,
                 activeTable,
                 activeDeviceCount,
                 baseAddr](int index) {
                    pollingResponseOrchestrator_.HandleNoReply({
                        baseAddr,
                        index,
                        activeDeviceCount,
                        activeTable,
                        args.workTable,
                        args.calibrationTable,
                        &excludedRows,
                        &statusBarCoordinator,
                        args.cachePollingRowState
                    });
                },
                [this,
                 &excludedRows,
                 &statusBarCoordinator,
                 &args,
                 activeTable,
                 activeDeviceCount,
                 baseAddr](int index) {
                    pollingResponseOrchestrator_.HandleNoReply({
                        baseAddr,
                        index,
                        activeDeviceCount,
                        activeTable,
                        args.workTable,
                        args.calibrationTable,
                        &excludedRows,
                        &statusBarCoordinator,
                        args.cachePollingRowState
                    });
                },
                [this, &args](int) {
                    pollingResponseOrchestrator_.HandleAfterResponse({
                        args.tabIndex == args.calibrationTabIndex,
                        args.refreshCalibrationSelection
                    });
                }
            };
            pollPresenter_.Tick(context);
        },
        [onTick = args.tickRangeWriteOperation, baseAddr = args.pollBaseAddress]() {
            if (onTick)
                onTick(baseAddr);
        },
        args.refreshActionButtons
    };

    pollEngineController_.TickRange(rangeContext);
}

void PollingOrchestrator::ShowWorkContextMenu(const WorkContextMenuArgs& args)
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
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kLifeCounter),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kLifeCounter),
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
            if (targetRow < 0 || targetRow >= manager->SessionCount())
                return;

            app::ui::services::TempCompChartService::Context chartContext;
            chartContext.parent = parent;
            chartContext.absoluteAddr = baseAddr + targetRow;
            chartContext.portOpen = manager->IsPortOpen();
            chartContext.connected = manager->StateAt(targetRow).Connected;

            auto data = manager->ResultAt(targetRow);
            chartContext.data = data.get();
            chartContext.capabilities = manager->CapabilitiesAt(targetRow);
            chartContext.createIfMissing = true;
            pollingTabsFeature_.ShowTempCompChart(chartContext);
        },
        systemInfoActionHandler,
        args.onResetDevice
    });
}

void PollingOrchestrator::ShowCalibrationContextMenu(const CalibrationContextMenuArgs& args)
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
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kSystemInfo),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kCalibration),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kLifeCounter),
        args.hasAccess != nullptr && args.hasAccess(app::core::access_keys::kLifeCounter),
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
        args.onCalibrateCurrentPgs,
        systemInfoActionHandler,
        args.onResetCalibration,
        args.onResetDevice
    });
}
} // namespace app::orchestration
