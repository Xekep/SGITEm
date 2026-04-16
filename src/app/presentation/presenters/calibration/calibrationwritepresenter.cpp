#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
namespace
{
constexpr int kCalibConnectRetryAttempts = 2;
constexpr int kCalibWriteWaitMaxTicks = 400;
constexpr int kCalibWriteUnknownGraceTicks = 20;
constexpr qint64 kFreshCalibrationSnapshotMaxAgeMs = 150;

qint64 monotonicNowMs()
{
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

bool isFreshCalibrationSnapshot(const device::DeviceSnapshot& snapshot, qint64 nowMs)
{
    if (!snapshot.state.Connected || snapshot.state.Busy || !snapshot.state.NoError || snapshot.data == nullptr)
        return false;
    if (snapshot.lastSuccessfulReadMonotonicMs <= 0)
        return false;
    return (nowMs - snapshot.lastSuccessfulReadMonotonicMs) <= kFreshCalibrationSnapshotMaxAgeMs;
}

bool isKnownLegacySnapshot(const device::DeviceSnapshot& snapshot)
{
    return snapshot.protocol == device::ActiveProtocol::Legacy || snapshot.isDeprecatedProtocol;
}

bool applyCalibrationByGasMix(
    int currentGasMix,
    int sensorType,
    const std::vector<numeric::fixed>& gasMixValues,
    uint orgId,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix1,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix2,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix3,
    int deviceIndex)
{
    if (currentGasMix == 0)
    {
        if (gasMixValues.size() < 1)
            return false;
        setGasMix1(deviceIndex, gasMixValues[0], orgId);
        return true;
    }
    if (currentGasMix == 1)
    {
        if (gasMixValues.size() < 2)
            return false;
        setGasMix2(deviceIndex, gasMixValues[1], orgId);
        return true;
    }
    if (currentGasMix == 2 && sensorType == FLAG_CH4_TYPE)
    {
        if (gasMixValues.size() < 3)
            return false;
        setGasMix3(deviceIndex, gasMixValues[2], orgId);
        return true;
    }
    return false;
}

bool tryApplyCalibrationFromSnapshot(
    const device::DeviceSnapshot& snapshot,
    int currentGasMix,
    uint orgId,
    const std::function<std::vector<numeric::fixed>(int)>& gasMixValuesForSensor,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix1,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix2,
    const std::function<void(int, numeric::fixed, uint)>& setGasMix3,
    int deviceIndex)
{
    if (snapshot.data == nullptr)
        return false;

    const auto gasMixValues = gasMixValuesForSensor(snapshot.data->Type.SensorType);
    return applyCalibrationByGasMix(
        currentGasMix,
        snapshot.data->Type.SensorType,
        gasMixValues,
        orgId,
        setGasMix1,
        setGasMix2,
        setGasMix3,
        deviceIndex);
}
} // namespace

void CalibrationWritePresenter::TickSingle(SingleCalibrationContext& context) const
{
    uint& state = context.workflow.state.writeCalibState;
    const int deviceIndex = static_cast<int>(context.workflow.deviceAddr);
    const auto currentState = context.getState(deviceIndex);
    const auto tryReadKnownLegacySession = [&]() -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isKnownLegacySnapshot(snapshot))
            return false;

        context.workflow.resetWaitConnectState();
        context.requestData(deviceIndex);
        state = 1;
        return true;
    };
    const auto trySendFromFreshSnapshot = [&]() -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isFreshCalibrationSnapshot(snapshot, monotonicNowMs()))
            return false;

        context.workflow.resetWriteCalibState();
        context.workflow.resetWaitConnectState();
        const bool sent = tryApplyCalibrationFromSnapshot(
            snapshot,
            context.currentGasMix,
            context.orgId,
            context.gasMixValuesForSensor,
            context.setGasMix1,
            context.setGasMix2,
            context.setGasMix3,
            deviceIndex);
        if (sent)
        {
            context.workflow.state.waitWriteOkTicks = 0;
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else
        {
            context.verifyData(false);
            context.workflow.resumePollingFromStart();
        }
        return true;
    };

    if (state == 0)
    {
        if (currentState.Connected)
        {
            if (trySendFromFreshSnapshot())
                return;
            context.requestData(deviceIndex);
            state = 1;
            return;
        }

        if (tryReadKnownLegacySession())
            return;

        if (context.connectDevice)
        {
            context.workflow.resetWaitConnectState();
            context.connectDevice(deviceIndex, context.baseAddr + deviceIndex);
            state = 3;
            return;
        }

        context.verifyData(false);
        context.workflow.resetWriteCalibState();
        context.workflow.resetWaitConnectState();
        context.workflow.resumePollingFromStart();
        return;
    }

    if (state == 3)
    {
        if (currentState.Busy)
            return;

        if (currentState.Connected)
        {
            if (trySendFromFreshSnapshot())
                return;
            context.workflow.resetWaitConnectState();
            context.requestData(deviceIndex);
            state = 1;
            return;
        }

        if (context.workflow.state.waitConnectTicks < kCalibConnectRetryAttempts && context.connectDevice)
        {
            ++context.workflow.state.waitConnectTicks;
            context.connectDevice(deviceIndex, context.baseAddr + deviceIndex);
            return;
        }

        context.verifyData(false);
        context.workflow.resetWriteCalibState();
        context.workflow.resetWaitConnectState();
        context.workflow.resumePollingFromStart();
        return;
    }

    if (state != 1)
        return;

    if (currentState.Busy)
        return;

    context.workflow.resetWriteCalibState();
    context.workflow.resetWaitConnectState();
    const bool noError = currentState.NoError;
    auto buffer = noError ? context.getResult(deviceIndex) : nullptr;
    if (buffer != nullptr)
    {
        const auto gasMixValues = context.gasMixValuesForSensor(buffer->Type.SensorType);
        const bool sent = applyCalibrationByGasMix(
            context.currentGasMix,
            buffer->Type.SensorType,
            gasMixValues,
            context.orgId,
            context.setGasMix1,
            context.setGasMix2,
            context.setGasMix3,
            deviceIndex);
        if (sent)
        {
            context.workflow.state.waitWriteOkTicks = 0;
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else
        {
            context.verifyData(false);
            context.workflow.resumePollingFromStart();
        }
    }
    else
    {
        context.verifyData(false);
        context.workflow.resumePollingFromStart();
    }
}

void CalibrationWritePresenter::TickBatch(BatchCalibrationContext& context) const
{
    uint& state = context.workflow.state.writeCalibAllState;
    int& index = context.workflow.state.writeCalibAllCount;
    const bool hasExplicitTargets = !context.targetRows.isEmpty();
    const int maxCount = hasExplicitTargets ? context.targetRows.size() : context.calibrationDeviceCount;
    auto finishAll = [&context]() {
        context.workflow.resetWriteCalibAllState();
        context.workflow.resetWaitConnectState();
        context.workflow.resetWaitWriteState();
        if (context.releaseExclusiveWriteWindow)
            context.releaseExclusiveWriteWindow();
        context.workflow.resumePollingFromStart();
        context.onEndSending();
    };

    auto resolveDeviceIndex = [&](int cursor) -> int {
        if (hasExplicitTargets)
        {
            if (cursor < 0 || cursor >= context.targetRows.size())
                return -1;
            return context.targetRows[cursor];
        }
        return cursor;
    };
    auto tryStartWriteFromFreshSnapshot = [&](int deviceIndex) -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isFreshCalibrationSnapshot(snapshot, monotonicNowMs()))
            return false;

        const bool sent = tryApplyCalibrationFromSnapshot(
            snapshot,
            context.currentGasMix,
            context.orgId,
            context.gasMixValuesForSensor,
            context.setGasMix1,
            context.setGasMix2,
            context.setGasMix3,
            deviceIndex);
        if (!sent)
        {
            context.onDataSent(app::core::utf8::u8s(u8"Невозможно градуировать датчик %1 выбранным ПГС")
                .arg(context.baseAddr + deviceIndex), false);
            ++index;
            return true;
        }

        context.workflow.resetWaitConnectState();
        context.workflow.resetWaitWriteState();
        state = 2;
        return true;
    };
    auto tryReadKnownLegacySession = [&](int deviceIndex) -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isKnownLegacySnapshot(snapshot))
            return false;

        context.workflow.resetWaitConnectState();
        context.requestData(deviceIndex);
        state = 1;
        return true;
    };

    int excludedInCalibrationRange = 0;
    if (!hasExplicitTargets)
    {
        for (int i = 0; i < context.calibrationDeviceCount; ++i)
        {
            if (context.excluded.contains(i))
                ++excludedInCalibrationRange;
        }
    }

    if (state == 0)
    {
        if (!hasExplicitTargets && excludedInCalibrationRange == context.calibrationDeviceCount)
        {
            finishAll();
            return;
        }

        if (index < 0)
            index = 0;
        if (!hasExplicitTargets)
        {
            while (index < context.calibrationDeviceCount && context.excluded.contains(index))
                ++index;
        }

        if (index >= maxCount)
        {
            finishAll();
            return;
        }

        while (index < maxCount)
        {
            const int deviceIndex = resolveDeviceIndex(index);
            if (deviceIndex < 0 || deviceIndex >= context.calibrationDeviceCount)
            {
                ++index;
                continue;
            }

            if (context.ensureExclusiveWriteWindow &&
                !context.ensureExclusiveWriteWindow(deviceIndex))
            {
                if (context.refreshActionButtonsState)
                    context.refreshActionButtonsState();
                return;
            }

            if (context.getState(deviceIndex).Connected)
            {
                if (tryStartWriteFromFreshSnapshot(deviceIndex))
                    return;
                context.requestData(deviceIndex);
                state = 1;
                return;
            }

            if (tryReadKnownLegacySession(deviceIndex))
                return;

            if (context.connectDevice)
            {
                context.workflow.resetWaitConnectState();
                context.connectDevice(deviceIndex, context.baseAddr + deviceIndex);
                state = 3;
                return;
            }

            if (hasExplicitTargets || !context.excluded.contains(deviceIndex))
                context.onDataSent(app::core::utf8::u8s(u8"Датчик %1 не найден").arg(context.baseAddr + deviceIndex), false);
            ++index;
        }
        return;
    }

    const int deviceIndex = resolveDeviceIndex(index);
    if (deviceIndex < 0 || deviceIndex >= context.calibrationDeviceCount)
    {
        state = 0;
        return;
    }

    if (state == 3)
    {
        const auto currentDeviceState = context.getState(deviceIndex);
        if (currentDeviceState.Busy)
            return;

        if (currentDeviceState.Connected)
        {
            context.workflow.resetWaitConnectState();
            if (tryStartWriteFromFreshSnapshot(deviceIndex))
                return;
            context.requestData(deviceIndex);
            state = 1;
            return;
        }

        if (context.workflow.state.waitConnectTicks < kCalibConnectRetryAttempts && context.connectDevice)
        {
            ++context.workflow.state.waitConnectTicks;
            context.connectDevice(deviceIndex, context.baseAddr + deviceIndex);
            return;
        }

        context.workflow.resetWaitConnectState();
        context.onDataSent(app::core::utf8::u8s(u8"Датчик %1 не найден").arg(context.baseAddr + deviceIndex), false);
        ++index;
        state = 0;
        return;
    }

    if (state == 1)
    {
        const auto deviceState = context.getState(deviceIndex);
        if (deviceState.Busy)
            return;

        if (!deviceState.NoError)
        {
            context.onDataSent(app::core::utf8::u8s(u8"Датчик %1 не найден").arg(context.baseAddr + deviceIndex), false);
            ++index;
            state = 0;
            return;
        }

        auto buffer = context.getResult(deviceIndex);
        if (buffer == nullptr)
        {
            context.onDataSent(app::core::utf8::u8s(u8"Датчик %1 не найден").arg(context.baseAddr + deviceIndex), false);
            ++index;
            state = 0;
            return;
        }

        const auto gasMixValues = context.gasMixValuesForSensor(buffer->Type.SensorType);
        const bool sent = applyCalibrationByGasMix(
            context.currentGasMix,
            buffer->Type.SensorType,
            gasMixValues,
            context.orgId,
            context.setGasMix1,
            context.setGasMix2,
            context.setGasMix3,
            deviceIndex);
        if (!sent)
        {
            context.onDataSent(app::core::utf8::u8s(u8"Невозможно градуировать датчик %1 выбранным ПГС")
                .arg(context.baseAddr + deviceIndex), false);
            ++index;
            state = 0;
            return;
        }

        context.workflow.resetWaitWriteState();
        state = 2;
        return;
    }

    if (context.isBusIdle && !context.isBusIdle())
    {
        if (++context.workflow.state.waitWriteOkTicks > kCalibWriteWaitMaxTicks)
        {
            context.workflow.resetWaitWriteState();
            context.onDataSent(app::core::utf8::u8s(u8"Ошибка подтверждения от датчика %1").arg(context.baseAddr + deviceIndex), false);
            ++index;
            state = 0;

            if (index >= maxCount)
                finishAll();
        }
        return;
    }

    const auto writeState = context.getState(deviceIndex);
    if (writeState.Busy)
    {
        if (++context.workflow.state.waitWriteOkTicks > kCalibWriteWaitMaxTicks)
        {
            context.workflow.resetWaitWriteState();
            context.onDataSent(app::core::utf8::u8s(u8"Ошибка подтверждения от датчика %1").arg(context.baseAddr + deviceIndex), false);
            state = 0;
        }
        return;
    }

    if (writeState.lastWriteResult == domain::DeviceOpResult::Unknown &&
        context.workflow.state.waitWriteOkTicks < kCalibWriteUnknownGraceTicks)
    {
        ++context.workflow.state.waitWriteOkTicks;
        return;
    }

    context.workflow.resetWaitWriteState();
    if (writeState.lastWriteResult == domain::DeviceOpResult::Success)
    {
        if (context.markPollingRowStale)
            context.markPollingRowStale(deviceIndex);
        context.onDataSent(app::core::utf8::u8s(u8"Отградуирован датчик %1").arg(context.baseAddr + deviceIndex), true);
    }
    else
        context.onDataSent(app::core::utf8::u8s(u8"Ошибка подтверждения от датчика %1").arg(context.baseAddr + deviceIndex), false);
    ++index;
    state = 0;

    if (index >= maxCount)
        finishAll();
}
} // namespace app::presentation::presenters



