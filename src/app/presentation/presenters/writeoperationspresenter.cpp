#include "app/presentation/presenters/writeoperationspresenter.h"

#include <QCoreApplication>

namespace app::presentation::presenters
{
namespace
{
constexpr int kWaitWriteOkMaxTicks = 400;
constexpr int kTempConnectRetryAttempts = 1;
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

            if (context.getGasType && context.getGasType(index) == FLAG_CO_TYPE)
            {
                context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "CO датчик %1: температурная правка пропущена (запись не выполнялась)")
                                       .arg(context.baseAddr + index),
                                   true);
                ++index;
                continue;
            }

            if (context.isConnected(index))
            {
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

            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Датчик %1 не найден").arg(context.baseAddr + index), false);
            ++index;
        }

        return;
    }

    if (state == 1)
    {
        const auto deviceState = context.getState(index);
        if (deviceState.Busy)
            return;

        if (!deviceState.NoError)
        {
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Нет ответа от датчика %1").arg(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        auto data = context.getResult(index);
        if (data == nullptr)
        {
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Нет данных от датчика %1").arg(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        if (data->Type.SensorType == FLAG_CO_TYPE)
        {
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "CO датчик %1: температурная правка пропущена (запись не выполнялась)")
                                   .arg(context.baseAddr + index),
                               true);
            state = 0;
            ++index;
            return;
        }

        context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
        state = 2;
        return;
    }

    if (state == 3)
    {
        if (context.getGasType && context.getGasType(index) == FLAG_CO_TYPE)
        {
            context.workflow.resetWaitConnectState();
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "CO датчик %1: температурная правка пропущена (запись не выполнялась)")
                                   .arg(context.baseAddr + index),
                               true);
            state = 0;
            ++index;
            return;
        }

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
        context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Датчик %1 не найден").arg(context.baseAddr + index), false);
        state = 0;
        ++index;
        return;
    }

    if (state == 2)
    {
        const auto deviceState = context.getState(index);
        if (deviceState.Busy)
            return;

        if (deviceState.lastWriteResult == domain::DeviceOpResult::Success)
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Температурная правка внесена датчику %1").arg(context.baseAddr + index), true);
        else
            context.onDataSent(QCoreApplication::translate("WriteOperationsPresenter", "Ошибка внесения температурной правки датчику %1").arg(context.baseAddr + index), false);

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

    context.setPendingStatus(QCoreApplication::translate("WriteOperationsPresenter", "Сброс счетчиков датчика %1").arg(context.deviceAddr));
    context.resetCounters(index);
    context.workflow.resetWaitWriteState();
    context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
}

void WriteOperationsPresenter::TickResetLifetime(SingleDeviceWriteContext& context) const
{
    const int index = static_cast<int>(context.deviceAddr);
    const auto state = context.getState(index);
    if (state.Busy)
        return;

    context.setPendingStatus(QCoreApplication::translate("WriteOperationsPresenter", "Сброс времени жизни датчика %1").arg(context.deviceAddr));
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
        return;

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






