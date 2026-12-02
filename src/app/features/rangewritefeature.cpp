#include "app/features/rangewritefeature.h"

#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"
#include "app/presentation/presenters/resetpresenter.h"
#include "app/presentation/presenters/writeoperationspresenter.h"

#include <algorithm>

namespace app::features
{
using app::presentation::presenters::CalibrationWritePresenter;
using app::presentation::presenters::ResetPresenter;
using app::presentation::presenters::WriteOperationsPresenter;

void RangeWriteFeature::Tick(Context& context,
                             WriteOperationsPresenter& writeOperationsPresenter,
                             CalibrationWritePresenter& calibrationWritePresenter,
                             ResetPresenter& resetPresenter)
{
    switch (context.mode)
    {
    case app::workflow::Mode::WriteTempData:
        HandleWriteTempData(context, writeOperationsPresenter, context.baseAddr);
        break;
    case app::workflow::Mode::ResetCalibration:
        HandleResetCalibration(context, resetPresenter);
        break;
    case app::workflow::Mode::ResetCounters:
        HandleResetCounters(context, writeOperationsPresenter);
        break;
    case app::workflow::Mode::ResetTempData:
        HandleResetSensorResource(context, writeOperationsPresenter);
        break;
    case app::workflow::Mode::WaitWriteOk:
        HandleWaitWriteOk(context, writeOperationsPresenter);
        break;
    case app::workflow::Mode::WriteCalib:
        HandleWriteCalib(context, calibrationWritePresenter);
        break;
    case app::workflow::Mode::WriteCalibAll:
        HandleWriteCalibAll(context, calibrationWritePresenter, context.baseAddr);
        break;
    default:
        break;
    }
}

bool RangeWriteFeature::PrepareSingleDeviceWrite(Context& context, bool requireExclusiveWindow) const
{
    if (context.workflow == nullptr)
        return false;

    const auto target = context.workflow->activeRangeSession();
    const int sessionCount = std::min(context.deviceCount, context.activePollDeviceCount);
    if (!target || !target->matchesRange(context.baseAddr, sessionCount))
    {
        if (context.verifyData)
            context.verifyData(false);
        if (context.releaseExclusiveWriteWindow)
            context.releaseExclusiveWriteWindow();
        context.workflow->resumePollingFromStart();
        return false;
    }

    if (requireExclusiveWindow &&
        context.ensureExclusiveWriteWindow &&
        !context.ensureExclusiveWriteWindow(target->index.value))
    {
        if (context.refreshActionButtonsState)
            context.refreshActionButtonsState();
        return false;
    }

    return true;
}

WriteOperationsPresenter::SingleDeviceWriteContext
RangeWriteFeature::MakeSingleDeviceWriteContext(Context& context) const
{
    return WriteOperationsPresenter::SingleDeviceWriteContext{
        *context.workflow,
        context.defaultLife,
        context.getState,
        context.resetCounters,
        context.setPrimarySettings,
        context.verifyData,
        context.releaseExclusiveWriteWindow,
        context.setPendingStatus,
        context.isBusIdle
    };
}

void RangeWriteFeature::HandleWriteTempData(Context& context,
                                            WriteOperationsPresenter& writeOperationsPresenter,
                                            int baseAddr) const
{
    if (context.workflow == nullptr || context.excluded == nullptr)
        return;

    WriteOperationsPresenter::TempWriteContext presenterContext{
        *context.workflow,
        *context.excluded,
        context.activePollDeviceCount,
        baseAddr,
        context.tempValue,
        [getState = context.getState](int index) {
            return getState ? getState(index).Connected : false;
        },
        context.getGasType,
        context.tempCorrWriteScope,
        context.protocolNameAt,
        context.connectDevice,
        context.getState,
        context.requestData,
        context.getSnapshot,
        context.getResult,
        context.setTempCorr,
        context.disconnectSession,
        context.onDataSent,
        context.onEndSending
    };
    writeOperationsPresenter.TickTempWrite(presenterContext);
}

void RangeWriteFeature::HandleWriteCalib(Context& context,
                                         CalibrationWritePresenter& calibrationWritePresenter) const
{
    if (!PrepareSingleDeviceWrite(context, true))
        return;

    CalibrationWritePresenter::SingleCalibrationContext presenterContext{
        *context.workflow,
        context.currentGasMix,
        context.orgId,
        context.getState,
        context.connectDevice,
        context.requestData,
        context.getResult,
        context.getSnapshot,
        context.gasMixValuesForSensor,
        context.setGasMix1,
        context.setGasMix2,
        context.setGasMix3,
        context.verifyData
    };
    calibrationWritePresenter.TickSingle(presenterContext);
    if (context.workflow->mode() == app::workflow::Mode::SendRequestData &&
        context.releaseExclusiveWriteWindow)
    {
        context.releaseExclusiveWriteWindow();
    }
}

void RangeWriteFeature::HandleWriteCalibAll(Context& context,
                                            CalibrationWritePresenter& calibrationWritePresenter,
                                            int baseAddr)
{
    if (context.workflow == nullptr || context.excluded == nullptr)
        return;

    const auto* batch = context.workflow->activeCalibrationBatch();
    if (batch == nullptr)
        return;
    if (batch->phase == app::workflow::ActiveCalibrationBatch::Phase::Prepare &&
        batch->nextTarget == 0 && batch->sessionIndex < 0 && context.preservePollingRowVisuals)
        context.preservePollingRowVisuals();

    CalibrationWritePresenter::BatchCalibrationContext presenterContext{
        *context.workflow,
        *context.excluded,
        context.activePollDeviceCount,
        baseAddr,
        context.connectDevice,
        context.requestData,
        context.getSnapshot,
        context.setGasMix1,
        context.setGasMix2,
        context.setGasMix3,
        context.onDataSent,
        context.markPollingRowStale,
        context.onEndSending,
        context.ensureExclusiveWriteWindow,
        context.releaseExclusiveWriteWindow,
        context.isBusIdle
    };
    calibrationWritePresenter.TickBatch(presenterContext);
}

void RangeWriteFeature::HandleResetCalibration(Context& context, ResetPresenter& resetPresenter) const
{
    if (!PrepareSingleDeviceWrite(context, true))
        return;

    ResetPresenter::ResetCalibrationContext presenterContext{
        *context.workflow,
        context.deviceCount,
        context.resetCalibrationDrainTicks,
        context.getState,
        context.disconnectSession,
        context.isBusIdle,
        context.resetCalibration,
        context.verifyData,
        context.releaseExclusiveWriteWindow,
        context.refreshActionButtons,
        context.setPendingStatus
    };
    resetPresenter.TickResetCalibration(presenterContext);
}

void RangeWriteFeature::HandleResetCounters(Context& context,
                                            WriteOperationsPresenter& writeOperationsPresenter) const
{
    if (!PrepareSingleDeviceWrite(context, true))
        return;

    auto presenterContext = MakeSingleDeviceWriteContext(context);
    writeOperationsPresenter.TickResetCounters(presenterContext);
}

void RangeWriteFeature::HandleResetSensorResource(Context& context,
                                            WriteOperationsPresenter& writeOperationsPresenter) const
{
    if (!PrepareSingleDeviceWrite(context, true))
        return;

    auto presenterContext = MakeSingleDeviceWriteContext(context);
    writeOperationsPresenter.TickResetSensorResource(presenterContext);
}

void RangeWriteFeature::HandleWaitWriteOk(Context& context,
                                          WriteOperationsPresenter& writeOperationsPresenter) const
{
    if (!PrepareSingleDeviceWrite(context, false))
        return;

    auto presenterContext = MakeSingleDeviceWriteContext(context);
    writeOperationsPresenter.TickWaitWriteOk(presenterContext);
}
} // namespace app::features

