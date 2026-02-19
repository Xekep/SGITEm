#include "app/presentation/presenters/writeoperationspresenter.h"

namespace app::ui::presenters
{
namespace
{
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
} // namespace

void WriteOperationsPresenter::TickTempWrite(TempWriteContext& context) const
{
    auto finishAll = [&context]() {
        context.workflow.resetWriteTempState();
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        context.workflow.pollIndex = 0;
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
            if (context.isConnected(index))
            {
                context.requestData(index);
                state = 1;
                return;
            }

            if (!context.excluded.contains(index))
                context.onDataSent(QString("Датчик %1 не найден").arg(context.baseAddr + index), false);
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
            context.onDataSent(QString("Нет ответа от датчика %1").arg(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        auto data = context.getResult(index);
        if (data == nullptr)
        {
            context.onDataSent(QString("Нет данных от датчика %1").arg(context.baseAddr + index), false);
            state = 0;
            ++index;
            return;
        }

        if (data->Type.SensorType == FLAG_CO_TYPE)
        {
            context.onDataSent(QString("Темп. правка для CO датчика %1 не поддерживается")
                                   .arg(context.baseAddr + index),
                               false);
            state = 0;
            ++index;
            return;
        }

        context.setTempCorr(index, static_cast<int8_t>(context.tempValue));
        state = 2;
        return;
    }

    if (state == 2)
    {
        const auto deviceState = context.getState(index);
        if (deviceState.Busy)
            return;

        const bool legacyWriteAccepted =
            context.isDeprecated(index) && deviceState.Connected;

        if (deviceState.NoError || legacyWriteAccepted)
            context.onDataSent("Температурная правка внесена датчику " + QString::number(context.baseAddr + index), true);
        else
            context.onDataSent("Ошибка внесения температурной правки датчику " + QString::number(context.baseAddr + index), false);

        state = 0;
        ++index;
        if (index >= context.calibrationDeviceCount)
            finishAll();
    }
}

void WriteOperationsPresenter::TickCalibWrite(CalibWriteContext& context) const
{
    uint& state = context.workflow.state.writeCalibState;
    const int deviceIndex = static_cast<int>(context.workflow.deviceAddr);
    const auto currentState = context.getState(deviceIndex);

    if (!currentState.Connected)
    {
        context.verifyData(false);
        context.workflow.resetWriteCalibState();
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        context.workflow.pollIndex = 0;
        return;
    }

    if (state == 0)
    {
        context.requestData(deviceIndex);
        ++state;
        return;
    }

    if (currentState.Busy)
        return;

    context.workflow.resetWriteCalibState();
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
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        else
        {
            context.verifyData(false);
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            context.workflow.pollIndex = 0;
        }
    }
    else
    {
        context.verifyData(false);
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        context.workflow.pollIndex = 0;
    }
}

void WriteOperationsPresenter::TickCalibAllWrite(CalibAllWriteContext& context) const
{
    uint& state = context.workflow.state.writeCalibAllState;
    int& index = context.workflow.state.writeCalibAllCount;

    int excludedInCalibrationRange = 0;
    for (int i = 0; i < context.calibrationDeviceCount; ++i)
    {
        if (context.excluded.contains(i))
            ++excludedInCalibrationRange;
    }

    if (state == 0)
    {
        if (excludedInCalibrationRange == context.calibrationDeviceCount)
        {
            context.workflow.resetWriteCalibAllState();
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            context.workflow.pollIndex = 0;
            context.onEndSending();
            return;
        }

        ++index;
        while (index < context.calibrationDeviceCount && context.excluded.contains(index))
            ++index;

        if (index >= context.calibrationDeviceCount)
        {
            context.workflow.resetWriteCalibAllState();
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            context.workflow.pollIndex = 0;
            context.onEndSending();
            return;
        }

        while (index < context.calibrationDeviceCount)
        {
            if (context.getState(index).Connected)
            {
                context.requestData(index);
                ++state;
                return;
            }

            if (!context.excluded.contains(index))
                context.onDataSent(QString("Датчик %1 не найден").arg(context.baseAddr + index), false);
            ++index;
        }
        return;
    }

    if (state == 1)
    {
        if (context.getState(index).Busy)
            return;

        ++state;
        if (context.getState(index).NoError)
        {
            auto buffer = context.getResult(index);
            if (buffer == nullptr)
            {
                context.onDataSent(QString("Датчик %1 не найден ").arg(context.baseAddr + index), false);
            }
            else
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
                    index);
                if (!sent)
                    context.onDataSent(QString("Невозможно градуировать датчик %1 выбранным ПГС")
                        .arg(context.baseAddr + index), false);
            }
        }
        else
        {
            context.onDataSent(QString("Датчик %1 не найден ").arg(context.baseAddr + index), false);
            state = 0;
        }
        return;
    }

    if (context.getState(index).NoError)
        context.onDataSent("Отградуирован датчик " + QString::number(context.baseAddr + index), true);
    else
        context.onDataSent("Ошибка подтверждения от датчика " + QString::number(context.baseAddr + index), false);
    state = 0;
}
} // namespace app::ui::presenters


