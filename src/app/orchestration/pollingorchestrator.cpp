#include "app/orchestration/pollingorchestrator.h"

#include <QDateTime>
#include <QPointer>
#include <QProgressDialog>
#include <QTimer>

#include <utility>

#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/operationorchestrator.h"
#include "app/orchestration/pollingtableorchestrator.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/operationqueuepresenter.h"
#include "app/ui/theme.h"
#include "workflow/workflowcontroller.h"
#include "app/core/utf8text.h"

namespace app::orchestration
{
void PollingOrchestrator::BindTick(RuntimeBindings runtime, TableBindings tables,
                                  SettingsExchange settingsExchange, RangeWriteBindings rangeWrite)
{
    tickBindings_.emplace(TickBindings{
        std::move(runtime), std::move(tables), std::move(settingsExchange), std::move(rangeWrite)
    });
}

void PollingOrchestrator::TickUi(const TickInputs& inputs)
{
    if (!tickBindings_)
        return;

    const auto& bindings = *tickBindings_;
    const auto& runtime = bindings.runtime;
    const auto& tables = bindings.tables;
    if (kDedicatedDeviceSessionIndex >= runtime.sessions.SessionCount() || runtime.sessions.IsDiscoveryActive())
        return;

    const ActiveRange range{tables.view.AddressAt(0), tables.view.ActiveCount()};
    const bool portOpen = runtime.sessions.IsPortOpen();
    runtime.driver.Tick({
        &runtime.timer,
        inputs.tabIndex,
        polling::kWorkTabIndex,
        polling::kCalibrationTabIndex,
        kBroadcastResetPollHoldMs,
        [&runtime]() { return runtime.sessions.IsTransportIdle(); },
        runtime.tryAutoReconnectPort,
        [this, &bindings, &inputs]() { TickSettings(bindings, inputs); },
        [this, &bindings, &inputs, range, portOpen]() { TickActiveRange(bindings, inputs, range, portOpen); },
        tables.refreshActionButtons,
        [this, &tables, range]() {
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            if (!pollingSignalFeature_.ConsumeTooltipRefreshDue(nowMs, kSignalTooltipRefreshIntervalMs))
                return;

            pollingSignalFeature_.RefreshTooltipsForCurrentRange(
                range.baseAddress, range.deviceCount, tables.view.ExcludedRows());
            pollingSignalFeature_.RefreshVisibleTooltipAtCursor(
                range.baseAddress, range.deviceCount, tables.view.ExcludedRows());
        },
        [this, &runtime]() {
            pollingSignalFeature_.ResetScheduling();
            runtime.workflow.state.connectProbeBudget = 0;
            runtime.workflow.state.transientNoReplyBudget = 0;
            pollingSignalFeature_.ResetStats();
            runtime.operations.ReportCurrentResult(runtime.workflow,
                app::core::utf8::u8s(u8"Широковещательный сброс всех датчиков"), true);
            runtime.operations.FinishCurrentProgress(runtime.workflow);
        }
    });
}

void PollingOrchestrator::StartDiscovery(std::function<void(const QVector<int>&)> applyAddresses)
{
    if (!tickBindings_)
        return;

    const auto& bindings = *tickBindings_;
    const auto& runtime = bindings.runtime;
    const auto& tables = bindings.tables;
    const auto& exchange = bindings.settingsExchange;
    if (runtime.sessions.IsDiscoveryActive())
        return;
    if (!runtime.sessions.IsPortOpen())
    {
        pollingStatusFeature_.ShowActionResultToast(&tables.parent, runtime.statusBar,
            app::core::utf8::u8s(u8"Откройте COM-порт для автопоиска"), false, true);
        return;
    }
    if (!runtime.queue.Empty() || runtime.workflow.hasActiveRangeOperation() ||
        runtime.workflow.mode() == app::workflow::Mode::WriteSettings ||
        exchange.readInProgress() || exchange.writeStarted() || runtime.driver.IsBroadcastResetInProgress())
    {
        pollingStatusFeature_.ShowActionResultToast(&tables.parent, runtime.statusBar,
            app::core::utf8::u8s(u8"Дождитесь завершения операции с датчиками"), false, true);
        return;
    }

    auto* progress = new QProgressDialog(
        app::core::utf8::u8s(u8"Поиск датчиков по адресам 1–128…"),
        app::core::utf8::u8s(u8"Отмена"), 0, 0, &tables.parent);
    progress->setWindowTitle(app::core::utf8::u8s(u8"Автопоиск датчиков"));
    progress->setWindowModality(Qt::ApplicationModal);
    progress->setMinimumDuration(0);
    QObject::connect(progress, &QProgressDialog::canceled, progress,
                     [&sessions = runtime.sessions]() { sessions.CancelDiscovery(); });

    const bool started = runtime.sessions.StartDiscovery(
        [this, dialog = QPointer<QProgressDialog>(progress), apply = std::move(applyAddresses)]
        (std::optional<QVector<int>> addresses) {
            if (!dialog)
                return;
            const bool canceled = dialog->wasCanceled();
            dialog->hide();
            dialog->deleteLater();
            const auto& bindings = *tickBindings_;
            auto& workflow = bindings.runtime.workflow;
            workflow.resumePollingFromStart();
            workflow.resetWaitConnectState();
            workflow.state.connectProbeBudget = 0;
            workflow.state.transientNoReplyBudget = 0;
            workflow.state.lastSuccessfulModernPollIndex = -1;
            workflow.state.interModernGuardTicks = 0;
            workflow.state.modernConnectedReadMisses.fill(0);
            ResetCadence();
            pollingSignalFeature_.ResetScheduling();

            QString message;
            if (canceled || !addresses)
                message = app::core::utf8::u8s(u8"Автопоиск прерван");
            else if (addresses->isEmpty())
                message = app::core::utf8::u8s(u8"Датчики в диапазоне 1–128 не найдены");
            else
            {
                apply(*addresses);
                message = app::core::utf8::u8s(u8"Найдено датчиков: %1").arg(addresses->size());
            }
            pollingStatusFeature_.ShowActionResultToast(&bindings.tables.parent, bindings.runtime.statusBar,
                message, !canceled && addresses.has_value(), true);
        });
    if (started)
        progress->show();
    else
        progress->deleteLater();
}

void PollingOrchestrator::TickSettings(const TickBindings& bindings, const TickInputs& inputs)
{
    const auto& runtime = bindings.runtime;
    const auto& exchange = bindings.settingsExchange;
    const bool portOpen = runtime.sessions.IsPortOpen();
    if (portOpen && runtime.workflow.mode() != app::workflow::Mode::WriteSettings &&
        exchange.readInProgress())
    {
        return;
    }

    app::presentation::polling::PollEngineController::SettingsContext context{
        portOpen,
        inputs.tabIndex == polling::kSettingsTabIndex,
        kDedicatedDeviceSessionIndex,
        inputs.settingsAddress,
        exchange.writeStarted(),
        runtime.workflow,
        runtime.queue,
        operationQueuePresenter_,
        [&runtime](int index) {
            return runtime.operations.EnsureExclusiveWriteWindow(runtime.workflow, runtime.sessions, index);
        },
        [&runtime]() { runtime.operations.ReleaseExclusiveWriteWindow(runtime.workflow); },
        [&exchange](int, int address) { exchange.tick(address); },
        exchange.cancelWrite,
        bindings.tables.refreshActionButtons
    };
    pollEngineController_.TickSettings(context);
}

void PollingOrchestrator::TickRangeWrite(const TickBindings& bindings, const TickInputs& inputs, ActiveRange range)
{
    const auto& runtime = bindings.runtime;
    const auto& tables = bindings.tables;
    const auto& rangeWrite = bindings.rangeWrite;
    const auto inActiveRange = [range, &runtime](int row) {
        return row >= 0 && row < range.deviceCount && row < runtime.sessions.SessionCount();
    };
    runtime.operations.TickRangeWrite({
        range.baseAddress, &runtime.workflow, &tables.view.ExcludedRows(), &runtime.sessions,
        &rangeWrite.calibration, inputs.orgId, &rangeWrite.settings, range.deviceCount,
        inputs.temperatureCorrection, ::ui::theme::kDefaultLife, kResetCalibrationDrainTicks, kResetDeviceTimeoutTicks,
        tables.refreshActionButtons,
        [&tables, &inActiveRange](int row) {
            if (!inActiveRange(row))
                return;
            tables.view.MarkRowStale(row);
            tables.view.RedrawAllTables();
        },
        [this, range, &runtime, &tables, &inActiveRange]() {
            pollingVisualsFeature_.PreserveRowsForActiveRange(range.deviceCount, tables.view.ExcludedRows(),
                [this, &runtime, &tables, &inActiveRange](int row) {
                    return pollingVisualsFeature_.CurrentState(row, tables.view.ExcludedRows(),
                        [&runtime, &inActiveRange](int index) {
                            return inActiveRange(index) && runtime.sessions.StateAt(index).Connected;
                        },
                        [&runtime, &inActiveRange](int index) {
                            return inActiveRange(index) && runtime.sessions.IsDeprecatedProtocolAt(index);
                        });
                });
        },
        [this, &runtime](const QString& text) {
            pollingStatusFeature_.SetOperationPending(runtime.statusBar, text);
        },
        [&runtime]() {
            runtime.driver.SchedulePollingResumeDelay(QDateTime::currentMSecsSinceEpoch(), kBroadcastResetPollHoldMs);
        }
    });
}

void PollingOrchestrator::TickActiveRange(const TickBindings& bindings, const TickInputs& inputs,
                                          ActiveRange range, bool portOpen)
{
    const auto& runtime = bindings.runtime;
    runtime.workflow.normalizePollIndex(range.deviceCount - 1);

    app::presentation::polling::PollEngineController::RangeContext context{
        portOpen,
        true,
        runtime.workflow,
        runtime.queue,
        operationQueuePresenter_,
        pollCadenceController_,
        [this, &bindings, &inputs, range, portOpen]() {
            PollActiveRange(bindings.runtime, bindings.tables, inputs, range, portOpen);
        },
        [this, &bindings, &inputs, range]() { TickRangeWrite(bindings, inputs, range); },
        bindings.tables.refreshActionButtons
    };
    pollEngineController_.TickRange(context);
}

void PollingOrchestrator::PollActiveRange(const RuntimeBindings& runtime, const TableBindings& tables,
                                          const TickInputs& inputs, ActiveRange range, bool portOpen)
{
    auto& workflow = runtime.workflow;
    auto& deviceSessionManager = runtime.sessions;
    auto& statusBarCoordinator = runtime.statusBar;
    const auto& excludedRows = tables.view.ExcludedRows();
    const int activeMaxIndex = range.deviceCount - 1;
    auto* workTable = tables.view.WorkTable();
    auto* calibrationTable = tables.view.CalibrationTable();
    auto* activeTable = inputs.tabIndex == polling::kWorkTabIndex ? workTable : calibrationTable;

    const int baseAddr = range.baseAddress;
    const int activeDeviceCount = range.deviceCount;

    const auto cacheRowState = [&tables](int address, int row, bool noReply, bool deprecated) {
        tables.view.CacheRowState(address, row, noReply, deprecated);
    };
    const auto redrawRows = [&tables](QTableWidget* table) {
        if (table != nullptr)
            tables.view.RedrawRows(*table);
    };
    pollingSignalFeature_.ResetForNonPolledAddrs(baseAddr, activeDeviceCount, excludedRows);

    app::presentation::polling::PollPresenter::Context context{
        workflow,
        pollCadenceController_,
        excludedRows,
        activeDeviceCount,
        activeMaxIndex,
        baseAddr,
        inputs.legacyFallbackEnabled,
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
        [refresh = tables.refreshActionButtons]() {
            if (refresh)
                refresh();
        },
        [this, &statusBarCoordinator]() {
            pollingStatusFeature_.SetPollingIdle(statusBarCoordinator, app::core::utf8::u8s(u8"Опрос: ожидание"));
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
        [this, baseAddr, activeTable, &redrawRows](int index) {
            pollingSignalFeature_.OnScheduled(baseAddr + index);
            redrawRows(activeTable);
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
         &inputs,
         &tables,
         workTable,
         calibrationTable,
         &cacheRowState,
         &redrawRows,
         portOpen,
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
                inputs.tabIndex,
                polling::kWorkTabIndex,
                polling::kCalibrationTabIndex,
                baseAddr,
                index,
                activeDeviceCount,
                inputs.hasTempCompAccess,
                inputs.tempCompTableValid,
                deprecated,
                portOpen,
                &tables.parent,
                activeTable,
                workTable,
                calibrationTable,
                protocolName,
                data,
                capabilities,
                &excludedRows,
                &statusBarCoordinator,
                cacheRowState,
                redrawRows
            });
        },
        [this,
         &excludedRows,
         &statusBarCoordinator,
         workTable,
         calibrationTable,
         &redrawRows,
         activeTable,
         activeDeviceCount,
         baseAddr](int index) {
            pollingResponseOrchestrator_.HandleTransientNoReply({
                baseAddr,
                index,
                activeDeviceCount,
                activeTable,
                workTable,
                calibrationTable,
                &excludedRows,
                &statusBarCoordinator,
                redrawRows
            });
        },
        [this,
         &excludedRows,
         &statusBarCoordinator,
         workTable,
         calibrationTable,
         &cacheRowState,
         &redrawRows,
         activeTable,
         activeDeviceCount,
         baseAddr](int index) {
            pollingResponseOrchestrator_.HandleNoReply({
                baseAddr,
                index,
                activeDeviceCount,
                activeTable,
                workTable,
                calibrationTable,
                &excludedRows,
                &statusBarCoordinator,
                cacheRowState,
                redrawRows
            });
        },
        [this, &inputs, &tables](int) {
            pollingResponseOrchestrator_.HandleAfterResponse({
                inputs.tabIndex == polling::kCalibrationTabIndex,
                tables.refreshCalibrationSelection
            });
        }
    };
    pollPresenter_.Tick(context);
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

void PollingOrchestrator::CancelPollForRow(int row)
{
    if (!tickBindings_)
        return;

    const auto& runtime = tickBindings_->runtime;
    auto& workflow = runtime.workflow;
    if (row == workflow.pollIndex &&
        (workflow.mode() == app::workflow::Mode::WaitConnect || workflow.mode() == app::workflow::Mode::WaitResponse))
    {
        runtime.sessions.DisconnectAt(row);
        workflow.resetWaitConnectState();
        workflow.transitionTo(app::workflow::Mode::SendRequestData);
        pollCadenceController_.CompleteCycle(false);
    }
}
} // namespace app::orchestration
