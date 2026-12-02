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
    using Progress = app::workflow::SingleCalibrationProgress;
    using Phase = Progress::Phase;
    auto* progress = context.workflow.activeRangeProgress<Progress>();
    if (progress == nullptr)
        return;

    auto& phase = progress->phase;
    const int deviceIndex = progress->target.index.value;
    const int address = progress->target.address.value;
    const auto currentState = context.getState(deviceIndex);
    const auto tryReadKnownLegacySession = [&]() -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isKnownLegacySnapshot(snapshot))
            return false;

        progress->connectRetries = 0;
        context.requestData(deviceIndex);
        phase = Phase::Reading;
        return true;
    };
    const auto trySendFromFreshSnapshot = [&]() -> bool {
        if (!context.getSnapshot)
            return false;

        const auto snapshot = context.getSnapshot(deviceIndex);
        if (!isFreshCalibrationSnapshot(snapshot, monotonicNowMs()))
            return false;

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
            context.workflow.startWriteConfirmation();
        }
        else
        {
            context.verifyData(false);
            context.workflow.resumePollingFromStart();
        }
        return true;
    };

    if (phase == Phase::Prepare)
    {
        if (currentState.Connected)
        {
            if (trySendFromFreshSnapshot())
                return;
            context.requestData(deviceIndex);
            phase = Phase::Reading;
            return;
        }

        if (tryReadKnownLegacySession())
            return;

        if (context.connectDevice)
        {
            progress->connectRetries = 0;
            context.connectDevice(deviceIndex, address);
            phase = Phase::Connecting;
            return;
        }

        context.verifyData(false);
        context.workflow.resetWaitConnectState();
        context.workflow.resumePollingFromStart();
        return;
    }

    if (phase == Phase::Connecting)
    {
        if (currentState.Busy)
            return;

        if (currentState.Connected)
        {
            if (trySendFromFreshSnapshot())
                return;
            progress->connectRetries = 0;
            context.requestData(deviceIndex);
            phase = Phase::Reading;
            return;
        }

        if (progress->connectRetries < kCalibConnectRetryAttempts && context.connectDevice)
        {
            ++progress->connectRetries;
            context.connectDevice(deviceIndex, address);
            return;
        }

        context.verifyData(false);
        context.workflow.resetWaitConnectState();
        context.workflow.resumePollingFromStart();
        return;
    }

    if (phase != Phase::Reading)
        return;

    if (currentState.Busy)
        return;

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
            context.workflow.startWriteConfirmation();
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
    auto* batch = context.workflow.activeCalibrationBatch();
    if (!batch)
        return;

    using Phase = app::workflow::ActiveCalibrationBatch::Phase;
    const auto finish = [&]() {
        context.releaseExclusiveWriteWindow();
        context.workflow.resumePollingFromStart();
        context.onEndSending();
    };
    if (batch->nextTarget >= batch->request.addresses.size())
    {
        finish();
        return;
    }

    const int address = batch->request.addresses[batch->nextTarget];
    const int session = address - context.baseAddr;
    const auto completeTarget = [&](const QString& message, bool success) {
        context.onDataSent(message.arg(address), success);
        ++batch->nextTarget;
        batch->phase = Phase::Prepare;
        batch->sessionIndex = -1;
        batch->connectRetries = 0;
        batch->writeWaitTicks = 0;
        if (batch->nextTarget >= batch->request.addresses.size())
            finish();
    };
    if (session < 0 || session >= context.calibrationDeviceCount || context.excluded.contains(session) ||
        (batch->sessionIndex >= 0 && session != batch->sessionIndex))
    {
        if (batch->sessionIndex >= 0)
            context.releaseExclusiveWriteWindow();
        completeTarget(app::core::utf8::u8s(u8"Датчик %1 больше недоступен для градуировки"), false);
        return;
    }

    if (batch->phase == Phase::Prepare)
    {
        if (!context.ensureExclusiveWriteWindow(session))
            return;
        batch->sessionIndex = session;
    }

    const auto snapshot = context.getSnapshot(session);
    const auto& state = snapshot.state;
    const bool addressMatches = snapshot.data && snapshot.data->Nnum == address;
    constexpr auto notFound = u8"Датчик %1 не найден";
    constexpr auto unconfirmed = u8"Ошибка подтверждения от датчика %1";
    const auto send = [&]() {
        const int sensorType = snapshot.data->Type.SensorType;
        const auto& values = sensorType == FLAG_CO_TYPE ? batch->request.carbonMonoxideValues
                                                       : batch->request.methaneValues;
        if (!applyCalibrationByGasMix(batch->request.gasMix, sensorType, values,
                                      batch->request.organizationId, context.setGasMix1,
                                      context.setGasMix2, context.setGasMix3, session))
        {
            completeTarget(app::core::utf8::u8s(u8"Невозможно градуировать датчик %1 выбранным ПГС"), false);
            return;
        }
        batch->phase = Phase::Writing;
        batch->writeWaitTicks = 0;
    };
    const auto startRead = [&]() {
        batch->phase = Phase::Reading;
        context.requestData(session);
    };

    switch (batch->phase)
    {
    case Phase::Prepare:
        if (state.Busy)
            return;
        if (addressMatches && isFreshCalibrationSnapshot(snapshot, monotonicNowMs()))
        {
            send();
            return;
        }
        if (addressMatches && (state.Connected || isKnownLegacySnapshot(snapshot)))
        {
            startRead();
            return;
        }
        batch->phase = Phase::Connecting;
        context.connectDevice(session, address);
        return;

    case Phase::Connecting:
        if (state.Busy)
            return;
        if (state.Connected)
        {
            if (addressMatches && isFreshCalibrationSnapshot(snapshot, monotonicNowMs()))
                send();
            else
                startRead();
            return;
        }
        if (batch->connectRetries < kCalibConnectRetryAttempts)
        {
            ++batch->connectRetries;
            context.connectDevice(session, address);
            return;
        }
        completeTarget(app::core::utf8::u8s(notFound), false);
        return;

    case Phase::Reading:
        if (state.Busy)
            return;
        if (state.Connected && state.NoError && snapshot.data &&
            (addressMatches || (isKnownLegacySnapshot(snapshot) && snapshot.data->Nnum == 0)))
            send();
        else
            completeTarget(app::core::utf8::u8s(notFound), false);
        return;

    case Phase::Writing:
        if (state.Busy || !context.isBusIdle())
        {
            if (++batch->writeWaitTicks > kCalibWriteWaitMaxTicks)
                completeTarget(app::core::utf8::u8s(unconfirmed), false);
            return;
        }
        if (state.lastWriteResult == domain::DeviceOpResult::Unknown &&
            batch->writeWaitTicks < kCalibWriteUnknownGraceTicks)
        {
            ++batch->writeWaitTicks;
            return;
        }
        if (state.lastWriteResult == domain::DeviceOpResult::Success)
        {
            context.markPollingRowStale(session);
            completeTarget(app::core::utf8::u8s(u8"Отградуирован датчик %1"), true);
        }
        else
            completeTarget(app::core::utf8::u8s(unconfirmed), false);
        return;
    }
}
} // namespace app::presentation::presenters



