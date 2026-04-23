#include "app/presentation/presenters/writeoperationspresenter.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
namespace
{
constexpr int kWaitWriteOkMaxTicks = 400;
constexpr int kTempConnectRetryAttempts = 1;
constexpr qint64 kFreshTempSnapshotMaxAgeMs = 150;

qint64 monotonicNowMs()
{
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

bool isFreshTempSnapshot(const device::DeviceSnapshot& snapshot, int targetAddr, qint64 nowMs)
{
    if (!snapshot.state.Connected || snapshot.state.Busy || !snapshot.state.NoError || snapshot.data == nullptr)
        return false;
    if (snapshot.lastSuccessfulReadMonotonicMs <= 0)
        return false;
    if (targetAddr <= 0 || snapshot.data->Nnum != targetAddr)
        return false;
    return (nowMs - snapshot.lastSuccessfulReadMonotonicMs) <= kFreshTempSnapshotMaxAgeMs;
}

bool hasUsableTempSnapshot(const device::DeviceSnapshot& snapshot, int targetAddr)
{
    if (!snapshot.state.Connected || snapshot.state.Busy || !snapshot.state.NoError || snapshot.data == nullptr)
        return false;
    if (targetAddr <= 0 || snapshot.data->Nnum != targetAddr)
        return false;
    return true;
}

bool canDispatchAddressedTempWrite(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    if (!context.getState)
        return true;

    const auto state = context.getState(index);
    return state.Connected && state.NoError && !state.Busy;
}

bool isCoSnapshot(const device::DeviceSnapshot& snapshot)
{
    return snapshot.data != nullptr && snapshot.data->Type.SensorType == FLAG_CO_TYPE;
}

device::WriteScope tempCorrWriteScopeAt(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    if (!context.tempCorrWriteScope)
        return device::WriteScope::AddressedPerDevice;
    return context.tempCorrWriteScope(index);
}

QString protocolNameAt(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    if (!context.protocolNameAt)
        return QStringLiteral("UNKNOWN");
    const QString name = context.protocolNameAt(index).trimmed();
    return name.isEmpty() ? QStringLiteral("UNKNOWN") : name;
}

QString broadcastPrefix(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    return app::core::utf8::u8s(u8"Широковещательная %1")
        .arg(protocolNameAt(context, index));
}

QString tempCorrSkippedCoText(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Датчик %1: CO пропущен")
        .arg(absoluteAddr);
}

QString tempCorrNotFoundText(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Датчик %1 не найден")
        .arg(absoluteAddr);
}

QString tempCorrNoReplyText(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Нет ответа от датчика %1")
        .arg(absoluteAddr);
}

QString tempCorrSuccessText(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Внесена датчику %1")
        .arg(absoluteAddr);
}

QString tempCorrBroadcastSuccessText(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    return app::core::utf8::u8s(u8"%1: отправлен запрос температурной правки")
        .arg(broadcastPrefix(context, index));
}

QString tempCorrErrorText(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Ошибка внесения датчику %1")
        .arg(absoluteAddr);
}

QString tempCorrBroadcastErrorText(const WriteOperationsPresenter::TempWriteContext& context, int index)
{
    return app::core::utf8::u8s(u8"%1: ошибка отправки запроса температурной правки")
        .arg(broadcastPrefix(context, index));
}

void invalidateAddressedSessionsAfterBroadcast(const WriteOperationsPresenter::TempWriteContext& context, int broadcastIndex)
{
    if (!context.disconnectSession)
        return;

    for (int i = 0; i < context.calibrationDeviceCount; ++i)
    {
        if (i == broadcastIndex || context.excluded.contains(i))
            continue;

        if (tempCorrWriteScopeAt(context, i) != device::WriteScope::AddressedPerDevice)
            continue;

        const auto state = context.getState ? context.getState(i) : domain::DeviceState{};
        if (!state.Connected)
            continue;

        context.disconnectSession(i);
    }
}
}

void WriteOperationsPresenter::TickTempWrite(TempWriteContext& context) const
{
    auto finishAll = [&context]() {
        context.workflow.resetWriteTempState();
        context.workflow.resetWaitConnectState();
        context.workflow.resumePollingFromStart();
        context.onEndSending();
    };

    int excludedInCalibrationRange = 0;
    for (int i = 0; i < context.calibrationDeviceCount; ++i)
    {
        if (context.excluded.contains(i))
            ++excludedInCalibrationRange;
    }

    int& state = context.workflow.state.writeTempState;
    int& index = context.workflow.state.writeTempCount;

    if (excludedInCalibrationRange == context.calibrationDeviceCount)
    {
        finishAll();
        return;
    }

    if (state == 0)
    {
        while (index < context.calibrationDeviceCount && context.excluded.contains(index))
            ++index;

        if (index >= context.calibrationDeviceCount)
        {
            finishAll();
            return;
        }

        while (index < context.calibrationDeviceCount)
        {
            if (context.excluded.contains(index))
            {
                ++index;
                continue;
            }

            const bool broadcastWrite = tempCorrWriteScopeAt(context, index) == device::WriteScope::BroadcastPerBus;
            if (broadcastWrite && context.workflow.state.writeTempBroadcastHandled)
            {
                ++index;
                continue;
            }

            if (context.isConnected(index))
            {
                if (context.getSnapshot)
                {
                    const auto snapshot = context.getSnapshot(index);
                    if (isCoSnapshot(snapshot))
                    {
                        if (!broadcastWrite)
                            context.onDataSent(tempCorrSkippedCoText(context.baseAddr + index), true);
                        ++index;
                        continue;
                    }

                    const int absoluteAddr = context.baseAddr + index;
                    if (isFreshTempSnapshot(snapshot, absoluteAddr, monotonicNowMs()) ||
                        (tempCorrWriteScopeAt(context, index) == device::WriteScope::AddressedPerDevice &&
                         hasUsableTempSnapshot(snapshot, absoluteAddr)))
                    {
                        if (tempCorrWriteScopeAt(context, index) == device::WriteScope::AddressedPerDevice &&
                            !canDispatchAddressedTempWrite(context, index))
                        {
                            if (context.connectDevice)
                            {
                                context.workflow.resetWaitConnectState();
                                context.connectDevice(index, absoluteAddr);
                                state = 3;
                                return;
                            }
                        }
                        context.workflow.resetWaitConnectState();
                        context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
                        state = 2;
                        return;
                    }
                }

                context.requestData(index);
                state = 1;
                return;
            }

            if (context.connectDevice)
            {
                context.workflow.resetWaitConnectState();
                context.connectDevice(index, context.baseAddr + index);
                state = 3;
                return;
            }

            if (!broadcastWrite)
                context.onDataSent(tempCorrNotFoundText(context.baseAddr + index), false);
            ++index;
        }

        return;
    }

    if (state == 1)
    {
        const auto deviceState = context.getState(index);
        const bool broadcastWrite = tempCorrWriteScopeAt(context, index) == device::WriteScope::BroadcastPerBus;
        if (deviceState.Busy)
            return;

        if (!deviceState.NoError)
        {
            if (!broadcastWrite && context.getSnapshot)
            {
                const auto snapshot = context.getSnapshot(index);
                if (hasUsableTempSnapshot(snapshot, context.baseAddr + index) &&
                    canDispatchAddressedTempWrite(context, index))
                {
                    context.workflow.resetWaitConnectState();
                    context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
                    state = 2;
                    return;
                }
            }

            if (!broadcastWrite &&
                context.connectDevice &&
                context.workflow.state.waitConnectTicks < kTempConnectRetryAttempts)
            {
                ++context.workflow.state.waitConnectTicks;
                context.connectDevice(index, context.baseAddr + index);
                state = 3;
                return;
            }

            context.workflow.resetWaitConnectState();
            if (!broadcastWrite)
                context.onDataSent(tempCorrNoReplyText(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        auto data = context.getResult(index);
        if (data == nullptr)
        {
            if (!broadcastWrite && context.getSnapshot)
            {
                const auto snapshot = context.getSnapshot(index);
                if (hasUsableTempSnapshot(snapshot, context.baseAddr + index) &&
                    canDispatchAddressedTempWrite(context, index))
                {
                    context.workflow.resetWaitConnectState();
                    context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
                    state = 2;
                    return;
                }
            }

            if (!broadcastWrite &&
                context.connectDevice &&
                context.workflow.state.waitConnectTicks < kTempConnectRetryAttempts)
            {
                ++context.workflow.state.waitConnectTicks;
                context.connectDevice(index, context.baseAddr + index);
                state = 3;
                return;
            }

            context.workflow.resetWaitConnectState();
            if (!broadcastWrite)
                context.onDataSent(tempCorrNoReplyText(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        if (data->Type.SensorType == FLAG_CO_TYPE)
        {
            context.workflow.resetWaitConnectState();
            context.onDataSent(tempCorrSkippedCoText(context.baseAddr + index), true);
            state = 0;
            ++index;
            return;
        }

        if (tempCorrWriteScopeAt(context, index) == device::WriteScope::BroadcastPerBus &&
            context.workflow.state.writeTempBroadcastApplied)
        {
            state = 0;
            ++index;
            if (index >= context.calibrationDeviceCount)
                finishAll();
            return;
        }

        context.workflow.resetWaitConnectState();
        context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
        state = 2;
        return;
    }

    if (state == 3)
    {
        const auto deviceState = context.getState(index);
        if (deviceState.Busy)
            return;

        if (deviceState.Connected)
        {
            context.workflow.resetWaitConnectState();
            context.requestData(index);
            state = 1;
            return;
        }

        if (context.workflow.state.waitConnectTicks < kTempConnectRetryAttempts && context.connectDevice)
        {
            ++context.workflow.state.waitConnectTicks;
            context.connectDevice(index, context.baseAddr + index);
            return;
        }

        context.workflow.resetWaitConnectState();
        if (tempCorrWriteScopeAt(context, index) != device::WriteScope::BroadcastPerBus)
            context.onDataSent(tempCorrNotFoundText(context.baseAddr + index), false);
        state = 0;
        ++index;
        return;
    }

    if (state == 2)
    {
        const auto deviceState = context.getState(index);
        if (deviceState.Busy)
            return;

        const bool broadcastWrite = tempCorrWriteScopeAt(context, index) == device::WriteScope::BroadcastPerBus;
        if (broadcastWrite)
        {
            context.workflow.state.writeTempBroadcastApplied = true;
            context.workflow.state.writeTempBroadcastHandled = true;
            invalidateAddressedSessionsAfterBroadcast(context, index);
            context.onDataSent(
                tempCorrBroadcastSuccessText(context, index),
                true);
        }
        else if (deviceState.lastWriteResult == domain::DeviceOpResult::Success)
        {
            context.onDataSent(
                tempCorrSuccessText(context.baseAddr + index),
                true);
        }
        else
        {
            if (!broadcastWrite &&
                context.connectDevice &&
                context.workflow.state.waitConnectTicks < kTempConnectRetryAttempts &&
                (!deviceState.Connected || !deviceState.NoError))
            {
                ++context.workflow.state.waitConnectTicks;
                context.connectDevice(index, context.baseAddr + index);
                state = 3;
                return;
            }
            context.onDataSent(
                tempCorrErrorText(context.baseAddr + index),
                false);
        }

        state = 0;
        ++index;
        if (index >= context.calibrationDeviceCount)
            finishAll();
    }
}

void WriteOperationsPresenter::TickResetCounters(SingleDeviceWriteContext& context) const
{
    const int index = static_cast<int>(context.deviceAddr);
    const auto state = context.getState(index);
    if (state.Busy)
        return;

    context.setPendingStatus(app::core::utf8::u8s(u8"Сброс счетчиков датчика %1").arg(context.deviceAddr));
    context.resetCounters(index);
    context.workflow.resetWaitWriteState();
    context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
}

void WriteOperationsPresenter::TickResetSensorResource(SingleDeviceWriteContext& context) const
{
    const int index = static_cast<int>(context.deviceAddr);
    const auto state = context.getState(index);
    if (state.Busy)
        return;

    context.setPendingStatus(app::core::utf8::u8s(u8"Сброс времени жизни датчика %1").arg(context.deviceAddr));
    domain::PrimarySettings settings{};
    settings.Livecnt = context.defaultLife;
    settings.flags.LiveCounter = true;
    context.setPrimarySettings(index, settings);
    context.workflow.resetWaitWriteState();
    context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
}

void WriteOperationsPresenter::TickWaitWriteOk(SingleDeviceWriteContext& context) const
{
    if (context.isBusIdle && !context.isBusIdle())
    {
        if (++context.workflow.state.waitWriteOkTicks > kWaitWriteOkMaxTicks)
        {
            context.verifyData(false);
            context.releaseExclusiveWriteWindow();
            context.workflow.resetWaitWriteState();
            context.workflow.resumePollingFromStart();
        }
        return;
    }

    const int index = static_cast<int>(context.deviceAddr);
    const auto state = context.getState(index);
    if (state.Busy)
    {
        if (++context.workflow.state.waitWriteOkTicks > kWaitWriteOkMaxTicks)
        {
            context.verifyData(false);
            context.releaseExclusiveWriteWindow();
            context.workflow.resetWaitWriteState();
            context.workflow.resumePollingFromStart();
        }
        return;
    }

    context.workflow.resetWaitWriteState();
    context.verifyData(state.lastWriteResult == domain::DeviceOpResult::Success);
    context.releaseExclusiveWriteWindow();
    context.workflow.resumePollingFromStart();
}
} // namespace app::presentation::presenters







