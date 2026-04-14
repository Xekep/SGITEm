#include "app/orchestration/operationorchestrator.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>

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

void OperationOrchestrator::Enqueue(app::presentation::controllers::OperationQueueController& queue,
                                    app::workflow::Mode mode,
                                    std::optional<uint32_t> deviceAddr,
                                    int uiOperationId)
{
    operationLaunchFeature_.Enqueue(queue, mode, deviceAddr, uiOperationId);
}

int OperationOrchestrator::EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                                          app::workflow::Mode mode,
                                          std::optional<uint32_t> deviceAddr,
                                          QWidget* parent)
{
    return operationLaunchFeature_.EnqueueLoading(queue, mode, deviceAddr, parent);
}

int OperationOrchestrator::EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                                           app::workflow::Mode mode,
                                           std::optional<uint32_t> deviceAddr,
                                           const QString& title,
                                           int total,
                                           QWidget* parent)
{
    return operationLaunchFeature_.EnqueueProgress(queue, mode, deviceAddr, title, total, parent);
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
        for (int i = 0; i < deviceSessionManager.SessionCount(); ++i)
        {
            if (i == targetIndex)
                continue;
            deviceSessionManager.DisconnectAt(i);
        }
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

void OperationOrchestrator::ResetRangeWriteBatchState(app::workflow::WorkflowController& workflow)
{
    rangeWriteFeature_.ResetBatchState(workflow);
}

QVector<int>& OperationOrchestrator::CalibrationTargetRows()
{
    return rangeWriteFeature_.CalibrationTargetRows();
}

app::features::RangeWriteFeature::Context
OperationOrchestrator::BuildRangeWriteContext(const RangeWriteArgs& args) const
{
    app::features::RangeWriteFeature::Context context{};
    context.mode = args.workflow != nullptr ? args.workflow->currentMode : app::workflow::Mode::NOP;
    context.baseAddr = args.baseAddr;
    context.workflow = args.workflow;
    context.excluded = args.excluded;
    context.deviceCount = args.deviceSessionManager != nullptr ? args.deviceSessionManager->SessionCount() : 0;
    context.activePollDeviceCount = args.activePollDeviceCount;
    context.currentGasMix = args.calibrationOrchestrator != nullptr ? args.calibrationOrchestrator->CurrentGasMix() : 0;
    context.orgId = args.activate != nullptr ? static_cast<uint>(args.activate->GetOrgID()) : 0U;
    context.tempValue = args.tempValue;
    context.defaultLife = args.defaultLife;
    context.resetCalibrationDrainTicks = args.resetCalibrationDrainTicks;
    context.refreshActionButtonsState = args.refreshActionButtonsState;
    context.refreshActionButtons = args.refreshActionButtonsState;
    context.ensureExclusiveWriteWindow = args.ensureExclusiveWriteWindow;
    context.isBusIdle = args.isBusIdle;
    context.verifyData = args.verifyData;
    context.markPollingRowStale = args.markPollingRowStale;
    context.tempCorrWriteScope = args.tempCorrWriteScope;
    context.protocolNameAt = args.protocolNameAt;
    context.preservePollingRowVisuals = args.preservePollingRowVisuals;
    context.releaseExclusiveWriteWindow = args.releaseExclusiveWriteWindow;
    context.onDataSent = args.onDataSent;
    context.onEndSending = args.onEndSending;
    context.setPendingStatus = args.setPendingStatus;
    context.onResetDevice = args.onResetDevice;
    context.onResetAllDevices = args.onResetAllDevices;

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

void OperationOrchestrator::TickRangeWrite(const RangeWriteArgs& args,
                                           app::orchestration::CalibrationOrchestrator& calibrationOrchestrator)
{
    auto context = BuildRangeWriteContext(args);
    rangeWriteFeature_.Tick(
        context,
        writeOperationsPresenter_,
        calibrationOrchestrator.WritePresenter(),
        resetPresenter_);
}

void OperationOrchestrator::QueueResetDevice(const QueueResetDeviceArgs& args)
{
    if (args.workflow == nullptr || args.operationQueue == nullptr || args.pollCadenceController == nullptr)
        return;

    args.operationQueue->Clear();
    args.workflow->currentMode = app::workflow::Mode::SendRequestData;
    args.workflow->state.suppressActionResultTooltip = true;
    args.workflow->resetWaitConnectState();
    args.pollCadenceController->Reset();

    if (args.prepareUiForReset)
        args.prepareUiForReset();

    EnqueueProgress(
        *args.operationQueue,
        app::workflow::Mode::ResetDevice,
        args.deviceAddr,
        app::core::utf8::u8s(u8"Сброс датчиков"),
        1,
        args.parent);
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
        [manager = args.deviceSessionManager](int index) { manager->DisconnectAt(index); },
        [manager = args.deviceSessionManager](int index) { manager->ResetDeviceAt(index); },
        args.onDataSent,
        args.onEndSending,
        args.setPendingStatus,
        args.delayPollingResume
    };
    resetPresenter_.TickResetDevice(context);
}

void OperationOrchestrator::BeginBroadcastResetAll(const BroadcastResetArgs& args)
{
    if (args.workflow == nullptr ||
        args.operationQueue == nullptr ||
        args.pollCadenceController == nullptr ||
        args.deviceSessionManager == nullptr ||
        args.pollDriverFeature == nullptr ||
        args.statusBarCoordinator == nullptr)
    {
        return;
    }

    args.workflow->state.uiOperationId = AllocateOperationId();
    args.workflow->state.suppressActionResultTooltip = true;
    args.operationQueue->Clear();
    args.pollCadenceController->Reset();
    args.workflow->currentMode = app::workflow::Mode::SendRequestData;
    args.workflow->resetWaitConnectState();
    args.statusBarCoordinator->SetQuery(
        app::core::utf8::u8s(u8"Широковещательный сброс датчиков"));

    if (args.prepareUiForReset)
        args.prepareUiForReset();

    args.deviceSessionManager->DisconnectAll();
    args.deviceSessionManager->ResetDeviceBroadcast();
    args.deviceSessionManager->DisconnectAll();

    const bool pollTimerWasActive = (args.pollTimer != nullptr && args.pollTimer->isActive());
    if (args.pollTimer != nullptr && !args.pollTimer->isActive())
        args.pollTimer->start(args.pollDriverTickMs);

    args.pollDriverFeature->BeginBroadcastReset(
        pollTimerWasActive,
        QDateTime::currentMSecsSinceEpoch() + args.pollHoldMs);
}
} // namespace app::orchestration
