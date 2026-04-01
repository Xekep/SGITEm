#include "app/orchestration/pollingorchestrator.h"

#include "app/core/accesskeys.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QTableWidget>
#include <QTimer>

#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/operationorchestrator.h"
#include "app/orchestration/primarysettingsorchestrator.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/operationqueuepresenter.h"
#include "app/ui/windows/primarysettingstab.h"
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
int PollingOrchestrator::ActivePollDeviceCount(int currentCount)
{
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    return std::clamp(currentCount, 1, maxCount);
}

void PollingOrchestrator::HandleUiTabChanged(const UiTabChangeArgs& args, int& lastTabIndex)
{
    HandleTabChanged(
        {
            args.newTabIndex,
            lastTabIndex,
            0,
            1,
            2,
            kDedicatedDeviceSessionIndex,
            kPollDriverTickMs,
            kSettingsToPollingIdleWaitMs,
            kPollingTabEntryIdleWaitMs,
            args.pollBaseAddress,
            args.activeDeviceCount,
            args.pollTimer,
            args.workTable,
            args.calibrationTable,
            args.excludedRows,
            args.workflow,
            args.deviceSessionManager,
            args.pollDriverFeature,
            args.resetTableHeader,
            args.redrawAllPollingTables,
            args.redrawPollingRows,
            args.refreshSignalCellsForCurrentRange,
            args.syncExcludedRowInteractivity,
            args.applyPolledDeviceCountToTables,
            args.refreshCalibrationSelection,
            args.updateAddressControlPanel,
            args.refreshActionButtonsState
        },
        lastTabIndex);
}

void PollingOrchestrator::TickUi(const UiTickArgs& args)
{
    if (args.deviceSessionManager == nullptr ||
        args.pollDriverFeature == nullptr ||
        args.workflow == nullptr ||
        args.operationQueue == nullptr ||
        args.operationQueuePresenter == nullptr ||
        args.statusBarCoordinator == nullptr ||
        args.operationOrchestrator == nullptr ||
        args.primarySettingsOrchestrator == nullptr)
    {
        return;
    }

    const int sessionIndex = kDedicatedDeviceSessionIndex;
    if (sessionIndex < 0 || sessionIndex >= args.deviceSessionManager->SessionCount())
        return;

    args.pollDriverFeature->Tick({
        args.deviceSessionManager->Backend(),
        args.pollTimer,
        kDeviceSessionCount,
        args.tabIndex,
        0,
        1,
        2,
        kBroadcastResetPollHoldMs,
        args.tryAutoReconnectPort,
        [this, &args, sessionIndex]() {
            app::presentation::polling::PollEngineController::SettingsContext settingsContext{
                args.portOpen,
                args.tabIndex == 0,
                sessionIndex,
                args.settingsAddress,
                *args.workflow,
                *args.operationQueue,
                *args.operationQueuePresenter,
                [&args](int targetIndex) {
                    return args.operationOrchestrator->EnsureExclusiveWriteWindow(
                        *args.workflow,
                        *args.deviceSessionManager,
                        targetIndex);
                },
                [&args]() { args.operationOrchestrator->ReleaseExclusiveWriteWindow(*args.workflow); },
                [&args, this](int targetSessionIndex, int targetAddr) {
                    if (targetSessionIndex < 0 ||
                        targetSessionIndex >= args.deviceSessionManager->SessionCount())
                    {
                        return;
                    }

                    PrimarySettingsOrchestrator::TickPresenterArgs tickPresenterArgs;
                    tickPresenterArgs.session = &args.deviceSessionManager->SessionAt(targetSessionIndex);
                    tickPresenterArgs.workflow = args.workflow;
                    tickPresenterArgs.pendingPrimarySettings = args.pendingPrimarySettings;
                    tickPresenterArgs.pendingTempCompSettings = args.pendingTempCompSettings;
                    tickPresenterArgs.shouldWriteTempCompAfterPrimary = args.shouldWriteTempCompAfterPrimary;
                    tickPresenterArgs.targetSessionIndex = targetSessionIndex;
                    tickPresenterArgs.targetAddress = targetAddr;
                    tickPresenterArgs.emitVerifyData = args.emitVerifyDataForCurrentOperation;
                    tickPresenterArgs.pollingStatusFeature = &pollingStatusFeature_;
                    tickPresenterArgs.statusBarCoordinator = args.statusBarCoordinator;
                    args.primarySettingsOrchestrator->TickPresenter(tickPresenterArgs);
                },
                args.emitVerifyDataForCurrentOperation,
                args.refreshActionButtonsState
            };

            if (args.primarySettingsTab == nullptr || !args.primarySettingsTab->ReadInProgress())
                pollEngineController_.TickSettings(settingsContext);
        },
        [&args, this]() {
            app::presentation::polling::PollEngineController::RangeContext rangeContext{
                args.portOpen,
                false,
                *args.workflow,
                *args.operationQueue,
                *args.operationQueuePresenter,
                pollCadenceController_,
                []() {},
                []() {},
                args.refreshActionButtonsState
            };
            pollEngineController_.TickRange(rangeContext);
        },
        [&args, this]() {
            TickActiveRange({
                args.portOpen,
                args.tabIndex,
                1,
                2,
                args.pollBaseAddress,
                args.activeDeviceCount,
                args.legacyFallbackEnabled,
                args.hasTempCompAccess,
                args.tempCompTableValid,
                args.parent,
                args.workTable,
                args.calibrationTable,
                args.excludedRows,
                args.workflow,
                args.deviceSessionManager,
                args.operationQueue,
                args.operationQueuePresenter,
                args.statusBarCoordinator,
                args.refreshActionButtonsState,
                args.refreshCalibrationSelection,
                args.redrawPollingRows,
                args.tickRangeWriteOperation,
                args.cachePollingRowState
            });
        },
        args.refreshActionButtonsState,
        [&args, this]() {
            const qint64 tooltipNowMs = QDateTime::currentMSecsSinceEpoch();
            if (!pollingSignalFeature_.ConsumeTooltipRefreshDue(tooltipNowMs, kSignalTooltipRefreshIntervalMs))
                return;

            pollingSignalFeature_.RefreshTooltipsForCurrentRange(
                args.pollBaseAddress,
                args.activeDeviceCount,
                *args.excludedRows);
            pollingSignalFeature_.RefreshVisibleTooltipAtCursor(
                args.pollBaseAddress,
                args.activeDeviceCount,
                *args.excludedRows);
        },
        [&args, this]() {
            pollingSignalFeature_.ResetScheduling();
            args.workflow->state.connectProbeBudget = 0;
            args.workflow->state.transientNoReplyBudget = 0;
            pollingSignalFeature_.ResetStats();
            if (args.emitDataSentForCurrentOperation)
                args.emitDataSentForCurrentOperation(trMain("Широковещательный сброс всех датчиков"), true);
            if (args.emitEndDataSendingForCurrentOperation)
                args.emitEndDataSendingForCurrentOperation();
        }
    });
}

void PollingOrchestrator::HandleUiPollCountChanged(const UiPollCountChangeArgs& args) const
{
    if (args.pollDeviceCountCurrent == nullptr || args.pollBaseAddressCurrent == nullptr)
        return;

    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    *args.pollDeviceCountCurrent = std::clamp(args.requestedPollCount, 1, maxCount);

    const int maxBase = std::max(1, 247 - (*args.pollDeviceCountCurrent - 1));
    if (*args.pollBaseAddressCurrent > maxBase)
        *args.pollBaseAddressCurrent = maxBase;

    if (args.deviceSessionManager != nullptr)
        args.deviceSessionManager->DisconnectAll();
    if (args.applyPolledDeviceCountToTables)
        args.applyPolledDeviceCountToTables();
    if (args.syncSystemInfoPermissions)
        args.syncSystemInfoPermissions();
    if (args.refreshAddressControlPanel)
        args.refreshAddressControlPanel();
}

void PollingOrchestrator::RefreshUiAddressPanel(const UiAddressPanelArgs& args) const
{
    if (!args.applyPanelState)
        return;

    const int activeCount = ActivePollDeviceCount(args.pollDeviceCount);
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    const int maxBase = std::max(1, 247 - (activeCount - 1));
    const int pollBase = std::clamp(args.pollBaseAddress, 1, maxBase);
    const int pollEnd = pollBase + activeCount - 1;
    args.applyPanelState(
        args.currentTabIndex,
        args.settingsAddress,
        activeCount,
        maxCount,
        pollBase,
        pollEnd,
        pollBase > 1,
        pollBase < maxBase);
}

void PollingOrchestrator::HandleUiPollBaseAddressChanged(const UiPollBaseAddressChangeArgs& args)
{
    if (args.pollBaseAddressCurrent == nullptr)
        return;

    *args.pollBaseAddressCurrent = args.newBaseAddress;
    if (args.rebuildVisibleExcludedRows)
        args.rebuildVisibleExcludedRows();
    pollingVisualsFeature_.ClearAllDegraded();
    pollingVisualsFeature_.ClearAllStale();
    pollingVisualsFeature_.ClearAllPreserved();

    if (args.deviceSessionManager != nullptr)
        args.deviceSessionManager->DisconnectAll();
    if (args.syncSystemInfoPermissions)
        args.syncSystemInfoPermissions();
    if (args.onTabChangedCurrentIndex)
        args.onTabChangedCurrentIndex();
    if (args.restorePollingRowsForCurrentRange)
        args.restorePollingRowsForCurrentRange();
    if (args.refreshSignalCellsForCurrentRange)
        args.refreshSignalCellsForCurrentRange();
    if (args.refreshAddressControlPanel)
        args.refreshAddressControlPanel();
}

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
            const auto setViewportUpdatesEnabled = [](QTableWidget* table, bool enabled) {
                if (table != nullptr && table->viewport() != nullptr)
                    table->viewport()->setUpdatesEnabled(enabled);
            };

            const auto updateViewport = [](QTableWidget* table) {
                if (table != nullptr && table->viewport() != nullptr)
                    table->viewport()->update();
            };

            if (previousTabIndex == args.settingsTabIndex)
            {
                args.workflow->resetWaitConnectState();
                args.deviceSessionManager->DisconnectPollingSessions(args.dedicatedSessionIndex);
                pollingVisualsFeature_.MarkRowsStaleForActiveRange(
                    args.activeDeviceCount,
                    *args.excludedRows,
                    [this, workTable = args.workTable, calibrationTable = args.calibrationTable](int row) {
                        return pollingVisualsFeature_.HasVisibleData(row, workTable, calibrationTable);
                    });
            }

            const auto refreshVisibleTables = [&]() {
                if (args.redrawAllPollingTables)
                    args.redrawAllPollingTables();

                if (args.refreshSignalCellsForCurrentRange)
                    args.refreshSignalCellsForCurrentRange();
            };

            setViewportUpdatesEnabled(args.workTable, false);
            setViewportUpdatesEnabled(args.calibrationTable, false);
            refreshVisibleTables();
            setViewportUpdatesEnabled(args.workTable, true);
            setViewportUpdatesEnabled(args.calibrationTable, true);
            updateViewport(args.workTable);
            updateViewport(args.calibrationTable);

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
        [this, args, previousTabIndex](int tabIndex, QTableWidget* table) {
            args.workflow->state.connectProbeBudget = 0;
            args.workflow->state.transientNoReplyBudget = 0;
            pollingSignalFeature_.ResetScheduling();
            if (args.redrawPollingRows)
                args.redrawPollingRows(table);
            if (args.syncExcludedRowInteractivity)
                args.syncExcludedRowInteractivity();
            if (previousTabIndex == args.settingsTabIndex && args.applyPolledDeviceCountToTables)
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
                        args.cachePollingRowState,
                        args.redrawPollingRows
                    });
                },
                [this,
                 &excludedRows,
                 &statusBarCoordinator,
                 &args,
                 activeTable,
                 activeDeviceCount,
                 baseAddr](int index) {
                    pollingResponseOrchestrator_.HandleTransientNoReply({
                        baseAddr,
                        index,
                        activeDeviceCount,
                        activeTable,
                        args.workTable,
                        args.calibrationTable,
                        &excludedRows,
                        &statusBarCoordinator,
                        args.redrawPollingRows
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
                        args.cachePollingRowState,
                        args.redrawPollingRows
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
        [manager = args.deviceSessionManager](int index) -> std::optional<int> {
            auto data = manager->ResultAt(index);
            if (data == nullptr)
                return std::nullopt;
            return static_cast<int>(data->Type.SensorType);
        },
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
        args.onCalibrateCurrentPgs,
        systemInfoActionHandler,
        args.onResetCalibration,
        args.onResetDevice
    });
}

void PollingOrchestrator::SyncSystemInfoPermissions(
    const app::features::devicewindows::DeviceWindowsFeature::SyncSystemInfoPermissionsContext& context)
{
    pollingTabsFeature_.SyncSystemInfoPermissions(context);
}

void PollingOrchestrator::OpenTrendWindowForRow(
    const app::features::PollingTabsFeature::OpenTrendWindowContext& context)
{
    pollingTabsFeature_.OpenTrendWindowForRow(context);
}

void PollingOrchestrator::ShowTempCompChart(const app::ui::services::TempCompChartService::Context& context)
{
    pollingTabsFeature_.ShowTempCompChart(context);
}

void PollingOrchestrator::ResetForPortStarted()
{
    pollingStatusFeature_.SetIoVisible(true);
    pollingStatusFeature_.ResetIoIndicators();
    pollingStatusFeature_.ResetPollingStats();
    pollingSignalFeature_.ResetStats();
    pollingSignalFeature_.ResetScheduling();
    pollingVisualsFeature_.ClearAllNoReply();
    pollingVisualsFeature_.ClearAllDegraded();
    pollingVisualsFeature_.ClearAllStale();
    pollingVisualsFeature_.ClearAllPreserved();
}

void PollingOrchestrator::ResetForPortStopped()
{
    pollingStatusFeature_.SetIoVisible(false);
    pollingStatusFeature_.ResetPollingStats();
    pollingStatusFeature_.ResetIoIndicators();
    pollCadenceController_.Reset();
    pollingSignalFeature_.ResetStats();
    pollingSignalFeature_.ResetScheduling();
    pollingVisualsFeature_.ClearAllNoReply();
    pollingVisualsFeature_.ClearAllDegraded();
    pollingVisualsFeature_.ClearAllStale();
    pollingVisualsFeature_.ClearAllPreserved();
}

void PollingOrchestrator::ResetCadence()
{
    pollCadenceController_.Reset();
}

void PollingOrchestrator::CloseAllWindows()
{
    pollingTabsFeature_.CloseAllWindows();
}

bool PollingOrchestrator::HandleHeaderDragEvent(
    QObject* watched,
    QEvent* event,
    const app::presentation::controllers::HeaderDragSelectionController::Context& context)
{
    return headerDragSelectionController_.HandleEvent(watched, event, context);
}

void PollingOrchestrator::ApplyHeaderHighlight(QTableWidget* table,
                                               QItemSelectionModel* selectionModel,
                                               int activePollRow,
                                               const QVector<int>& excludedRows,
                                               const QColor& invertedBackground,
                                               const QColor& invertedForeground,
                                               const QColor& activePollBackground,
                                               const QColor& activePollForeground) const
{
    pollHeaderPresenter_.Apply(table,
                               selectionModel,
                               activePollRow,
                               excludedRows,
                               invertedBackground,
                               invertedForeground,
                               activePollBackground,
                               activePollForeground);
}
} // namespace app::orchestration
