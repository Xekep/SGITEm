#include "app/orchestration/pollingorchestrator.h"

#include <QCoreApplication>
#include <QTableWidget>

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
} // namespace app::orchestration
