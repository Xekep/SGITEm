#include "app/orchestration/operationorchestrator.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>

#include <algorithm>
#include <utility>

#include "app/core/activate.h"
#include "app/core/settings.h"
#include "app/features/polldriverfeature.h"
#include "app/orchestration/calibrationorchestrator.h"
#include "app/orchestration/devicesessionmanager.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/core/utf8text.h"

namespace app::orchestration
{
int OperationOrchestrator::AllocateOperationId()
{
    return operationLaunchFeature_.AllocateOperationId();
}

int OperationOrchestrator::EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                                          app::workflow::Mode mode,
                                          app::workflow::OperationTarget target,
                                          QWidget* parent)
{
    return operationLaunchFeature_.EnqueueLoading(queue, mode, target, parent);
}

int OperationOrchestrator::EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                                           app::workflow::Mode mode,
                                           app::workflow::OperationTarget target,
                                           const QString& title,
                                           int total,
                                           QWidget* parent)
{
    return operationLaunchFeature_.EnqueueProgress(queue, mode, target, title, total, parent);
}

void OperationOrchestrator::ShowLoading(int uiOperationId, QWidget* parent)
{
    operationLaunchFeature_.ShowLoading(uiOperationId, parent);
}

bool OperationOrchestrator::EnsureExclusiveWriteWindow(app::workflow::WorkflowController& workflow,
                                                       app::orchestration::DeviceSessionManager& deviceSessionManager,
                                                       int targetIndex)
{
    if (targetIndex < 0 || targetIndex >= deviceSessionManager.SessionCount())
        return false;

    if (!exclusiveWriteWindowActive_ || exclusiveWriteWindowTarget_ != targetIndex)
    {
        deviceSessionManager.PrepareExclusiveAccess(targetIndex);
        exclusiveWriteWindowActive_ = true;
        exclusiveWriteWindowTarget_ = targetIndex;
        workflow.resetWaitConnectState();
        return false;
    }

    if (!deviceSessionManager.IsTransportIdle())
    {
        ++workflow.state.waitConnectTicks;
        return false;
    }

    workflow.resetWaitConnectState();
    return true;
}

void OperationOrchestrator::ReleaseExclusiveWriteWindow(app::workflow::WorkflowController& workflow)
{
    exclusiveWriteWindowActive_ = false;
    exclusiveWriteWindowTarget_ = -1;
    workflow.resetWaitConnectState();
}

void OperationOrchestrator::QueueCalibrationBatch(app::presentation::controllers::OperationQueueController& queue,
                                                  app::workflow::CalibrationBatchRequest request, QWidget* parent)
{
    if (request.addresses.isEmpty())
        return;

    const int total = request.addresses.size();
    const int id = AllocateOperationId();
    if (!queue.Enqueue({app::workflow::Mode::WriteCalibAll, {}, id, std::move(request)}))
        return;
    operationLaunchFeature_.ShowProgress(app::core::utf8::u8s(u8"Градуировка датчиков"), total, id, parent);
}

void OperationOrchestrator::CancelCalibrationBatches(
    app::workflow::WorkflowController& workflow, app::presentation::controllers::OperationQueueController& queue)
{
    auto canceledIds = queue.RemoveCalibrationBatches();
    if (workflow.activeCalibrationBatch())
    {
        const int id = workflow.takeUiOperationId();
        workflow.resumePollingFromStart();
        ReleaseExclusiveWriteWindow(workflow);
        if (id > 0)
            canceledIds.prepend(id);
    }
    for (const int id : canceledIds)
    {
        emit feedback_.resultReported(id, app::core::utf8::u8s(u8"Градуировка прервана"), false);
        emit feedback_.progressFinished(id);
    }
}

void OperationOrchestrator::ReportCurrentResult(const app::workflow::WorkflowController& workflow,
                                                 const QString& text, bool success)
{
    emit feedback_.resultReported(std::max(0, workflow.state.uiOperationId), text, success);
}

void OperationOrchestrator::CancelForPortChange(
    app::workflow::WorkflowController& workflow, app::presentation::controllers::OperationQueueController& queue,
    bool clearPending)
{
    CancelCalibrationBatches(workflow, queue);
    QVector<int> ids;
    if (clearPending)
        ids = queue.TakePendingOperationIds();
    if (const int activeId = workflow.takeUiOperationId(); activeId > 0)
    {
        ids.prepend(activeId);
        workflow.resumePollingFromStart();
        workflow.state.suppressActionResultTooltip = false;
        ReleaseExclusiveWriteWindow(workflow);
    }

    for (const int id : ids)
        emit feedback_.operationCanceled(id, app::core::utf8::u8s(u8"Операция прервана"));
}

void OperationOrchestrator::FinishCurrentProgress(app::workflow::WorkflowController& workflow)
{
    const int id = std::max(0, workflow.takeUiOperationId());
    workflow.state.suppressActionResultTooltip = false;
    emit feedback_.progressFinished(id);
}

void OperationOrchestrator::ResumePollingAfterNavigation(app::workflow::WorkflowController& workflow)
{
    using app::workflow::Mode;
    if (workflow.mode() == Mode::WriteSettings || workflow.mode() == Mode::WriteCalibAll)
        return;

    const int canceledId = workflow.hasActiveRangeOperation() ? workflow.takeUiOperationId() : 0;
    if (canceledId > 0)
    {
        workflow.state.suppressActionResultTooltip = false;
        ReleaseExclusiveWriteWindow(workflow);
    }
    workflow.resumePolling();
    if (canceledId > 0)
        emit feedback_.operationCanceled(canceledId, app::core::utf8::u8s(u8"Операция прервана"));
}

void OperationOrchestrator::FinishVerification(app::workflow::WorkflowController& workflow, bool success,
                                                int baseAddr, int sessionCount,
                                                const std::function<void(int)>& markPollingRowStale)
{
    const int id = std::max(0, workflow.takeUiOperationId());
    const auto target = workflow.activeRangeSession();
    emit feedback_.verificationFinished(id, success);
    if (target && target->matchesRange(baseAddr, sessionCount) && markPollingRowStale)
        markPollingRowStale(target->index.value);
}

app::features::RangeWriteFeature::Context
OperationOrchestrator::BuildRangeWriteContext(const RangeWriteArgs& args)
{
    app::features::RangeWriteFeature::Context context{};
    context.mode = args.workflow != nullptr ? args.workflow->mode() : app::workflow::Mode::NOP;
    context.baseAddr = args.baseAddr;
    context.workflow = args.workflow;
    context.excluded = args.excluded;
    context.deviceCount = args.deviceSessionManager != nullptr ? args.deviceSessionManager->SessionCount() : 0;
    context.activePollDeviceCount = args.activePollDeviceCount;
    context.currentGasMix = args.calibrationOrchestrator != nullptr ? args.calibrationOrchestrator->CurrentGasMix() : 0;
    context.orgId = args.orgId;
    context.tempValue = args.tempValue;
    context.defaultLife = args.defaultLife;
    context.resetCalibrationDrainTicks = args.resetCalibrationDrainTicks;
    context.refreshActionButtonsState = args.refreshActionButtonsState;
    context.refreshActionButtons = args.refreshActionButtonsState;
    context.ensureExclusiveWriteWindow = [this, workflow = args.workflow, manager = args.deviceSessionManager](int index) {
        return EnsureExclusiveWriteWindow(*workflow, *manager, index);
    };
    context.isBusIdle = [manager = args.deviceSessionManager]() { return manager->IsTransportIdle(); };
    context.verifyData = [this, workflow = args.workflow, baseAddr = context.baseAddr,
                          sessionCount = std::min(context.deviceCount, context.activePollDeviceCount),
                          markStale = args.markPollingRowStale](bool success) {
        FinishVerification(*workflow, success, baseAddr, sessionCount, markStale);
    };
    context.markPollingRowStale = args.markPollingRowStale;
    context.preservePollingRowVisuals = args.preservePollingRowVisuals;
    context.releaseExclusiveWriteWindow = [this, workflow = args.workflow]() { ReleaseExclusiveWriteWindow(*workflow); };
    context.onDataSent = [this, workflow = args.workflow](const QString& text, bool success) {
        ReportCurrentResult(*workflow, text, success);
    };
    context.onEndSending = [this, workflow = args.workflow]() { FinishCurrentProgress(*workflow); };
    context.setPendingStatus = args.setPendingStatus;

    context.getState = [manager = args.deviceSessionManager](int index) { return manager->StateAt(index); };
    context.getGasType = [manager = args.deviceSessionManager](int index) { return manager->GasTypeAt(index); };
    context.tempCorrWriteScope = [manager = args.deviceSessionManager](int index) {
        return manager->TempCorrWriteScopeAt(index);
    };
    context.protocolNameAt = [manager = args.deviceSessionManager](int index) {
        return manager->ProtocolNameAt(index);
    };
    context.connectDevice = [manager = args.deviceSessionManager](int index, int absoluteAddr) {
        if (absoluteAddr < 0 || absoluteAddr > 255)
            return;
        manager->ConnectAt(index, absoluteAddr);
    };
    context.requestData = [manager = args.deviceSessionManager](int index) { manager->RequestDataAt(index); };
    context.getResult = [manager = args.deviceSessionManager](int index) { return manager->ResultAt(index); };
    context.getSnapshot = [manager = args.deviceSessionManager](int index) { return manager->SnapshotAt(index); };
    context.setTempCorr = [manager = args.deviceSessionManager](int index, int8_t temp) {
        manager->SetTempCorrAt(index, temp);
    };
    context.gasMixValuesForSensor =
        [settings = args.settings, calibration = args.calibrationOrchestrator](int sensorType) {
            return calibration->GasMixValuesForSensor(*settings, sensorType);
        };
    context.setGasMix1 = [manager = args.deviceSessionManager](int index, numeric::fixed value, uint orgId) {
        manager->SetGasMix1At(index, value, orgId);
    };
    context.setGasMix2 = [manager = args.deviceSessionManager](int index, numeric::fixed value, uint orgId) {
        manager->SetGasMix2At(index, value, orgId);
    };
    context.setGasMix3 = [manager = args.deviceSessionManager](int index, numeric::fixed value, uint orgId) {
        manager->SetGasMix3At(index, value, orgId);
    };
    context.resetCounters = [manager = args.deviceSessionManager](int index) {
        manager->ResetCountersAt(index);
    };
    context.setPrimarySettings =
        [manager = args.deviceSessionManager](int index, const domain::PrimarySettings& settings) {
            manager->SetPrimarySettingsAt(index, settings);
        };
    context.disconnectSession = [manager = args.deviceSessionManager](int index) {
        manager->DisconnectAt(index);
    };
    context.resetCalibration = [manager = args.deviceSessionManager](int index) {
        manager->ResetCalibrationAt(index);
    };
    return context;
}

void OperationOrchestrator::TickRangeWrite(const RangeWriteArgs& args)
{
    if (!args.workflow || !args.deviceSessionManager)
        return;
    if (args.workflow->mode() == app::workflow::Mode::ResetDevice)
    {
        TickResetDevice({args.baseAddr, args.addressedResetTimeoutTicks, args.workflow, args.deviceSessionManager,
                         args.setPendingStatus, args.delayPollingResume});
        return;
    }
    if (!args.calibrationOrchestrator || !args.settings)
        return;

    auto context = BuildRangeWriteContext(args);
    rangeWriteFeature_.Tick(
        context,
        writeOperationsPresenter_,
        args.calibrationOrchestrator->WritePresenter(),
        resetPresenter_);
}

void OperationOrchestrator::BindResetCommands(ResetBindings bindings)
{
    resetBindings_.emplace(std::move(bindings));
}

void OperationOrchestrator::CancelOperationsForReset(const ResetBindings& bindings)
{
    bindings.cancelSettingsWrite();
    CancelCalibrationBatches(bindings.workflow, bindings.queue);
    auto canceledIds = bindings.queue.TakePendingOperationIds();
    if (const int activeId = bindings.workflow.takeUiOperationId(); activeId > 0)
    {
        canceledIds.prepend(activeId);
        ReleaseExclusiveWriteWindow(bindings.workflow);
    }
    for (const int id : canceledIds)
        emit feedback_.operationCanceled(id, app::core::utf8::u8s(u8"Операция прервана"));
}

void OperationOrchestrator::QueueResetDevice(app::workflow::DeviceAddress address)
{
    if (!resetBindings_ || !address.isValid())
        return;

    const auto& bindings = *resetBindings_;
    CancelOperationsForReset(bindings);
    bindings.workflow.transitionTo(app::workflow::Mode::SendRequestData);
    bindings.workflow.state.suppressActionResultTooltip = true;
    bindings.workflow.resetWaitConnectState();
    bindings.cadence.Reset();

    bindings.prepareAddressedReset(address);

    EnqueueProgress(
        bindings.queue,
        app::workflow::Mode::ResetDevice,
        address,
        app::core::utf8::u8s(u8"Сброс датчиков"),
        1,
        &bindings.dialogParent);
}

void OperationOrchestrator::TickResetDevice(const ResetDeviceArgs& args)
{
    if (args.workflow == nullptr || args.deviceSessionManager == nullptr)
        return;

    app::presentation::presenters::ResetPresenter::ResetDeviceContext context{
        *args.workflow,
        args.baseAddr,
        args.deviceSessionManager->SessionCount(),
        args.timeoutTicks,
        [manager = args.deviceSessionManager](int index) { return manager->StateAt(index); },
        [manager = args.deviceSessionManager](int index, uint8_t address) { manager->ResetDeviceAt(index, address); },
        [this, workflow = args.workflow](const QString& text, bool success) {
            ReportCurrentResult(*workflow, text, success);
        },
        [this, workflow = args.workflow]() { FinishCurrentProgress(*workflow); },
        args.setPendingStatus,
        args.delayPollingResume
    };
    resetPresenter_.TickResetDevice(context);
}

void OperationOrchestrator::BeginBroadcastResetAll()
{
    if (!resetBindings_)
        return;

    const auto& bindings = *resetBindings_;
    if (!bindings.sessions.IsPortOpen())
    {
        emit feedback_.resultReported(0, app::core::utf8::u8s(u8"Ошибка: COM-порт закрыт"), false);
        return;
    }

    CancelOperationsForReset(bindings);
    bindings.workflow.state.uiOperationId = AllocateOperationId();
    bindings.workflow.state.suppressActionResultTooltip = true;
    bindings.cadence.Reset();
    bindings.workflow.transitionTo(app::workflow::Mode::SendRequestData);
    bindings.workflow.resetWaitConnectState();
    bindings.status.SetQuery(
        app::core::utf8::u8s(u8"Широковещательный сброс датчиков"));

    bindings.prepareBroadcastReset();

    bindings.sessions.DisconnectAll();
    bindings.sessions.ResetDeviceBroadcast();
    bindings.sessions.DisconnectAll();

    const bool pollTimerWasActive = bindings.timer.isActive();
    if (!pollTimerWasActive)
        bindings.timer.start(bindings.pollDriverTickMs);

    bindings.driver.BeginBroadcastReset(
        pollTimerWasActive,
        QDateTime::currentMSecsSinceEpoch() + bindings.pollHoldMs);
}
} // namespace app::orchestration
