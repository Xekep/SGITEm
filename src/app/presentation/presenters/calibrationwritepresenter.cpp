#include "app/presentation/presenters/calibrationwritepresenter.h"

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

void CalibrationWritePresenter::TickSingle(SingleCalibrationContext& context) const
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
        {
            context.workflow.state.waitWriteOkTicks = 0;
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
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

void CalibrationWritePresenter::TickBatch(BatchCalibrationContext& context) const
{
    uint& state = context.workflow.state.writeCalibAllState;
    int& index = context.workflow.state.writeCalibAllCount;

    const bool hasExplicitTargets = !context.targetRows.isEmpty();
    auto resolveDeviceIndex = [&](int cursor) -> int {
        if (hasExplicitTargets)
        {
            if (cursor < 0 || cursor >= context.targetRows.size())
                return -1;
            return context.targetRows[cursor];
        }
        return cursor;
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
            context.workflow.resetWriteCalibAllState();
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            context.workflow.pollIndex = 0;
            context.onEndSending();
            return;
        }

        ++index;
        if (!hasExplicitTargets)
        {
            while (index < context.calibrationDeviceCount && context.excluded.contains(index))
                ++index;
        }

        const int maxCount = hasExplicitTargets ? context.targetRows.size() : context.calibrationDeviceCount;
        if (index >= maxCount)
        {
            context.workflow.resetWriteCalibAllState();
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            context.workflow.pollIndex = 0;
            context.onEndSending();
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

            if (context.getState(deviceIndex).Connected)
            {
                context.requestData(deviceIndex);
                ++state;
                return;
            }

            if (hasExplicitTargets || !context.excluded.contains(deviceIndex))
                context.onDataSent(QString("Датчик %1 не найден").arg(context.baseAddr + deviceIndex), false);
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

    if (state == 1)
    {
        if (context.getState(deviceIndex).Busy)
            return;

        ++state;
        if (context.getState(deviceIndex).NoError)
        {
            auto buffer = context.getResult(deviceIndex);
            if (buffer == nullptr)
            {
                context.onDataSent(QString("Датчик %1 не найден ").arg(context.baseAddr + deviceIndex), false);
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
                    deviceIndex);
                if (!sent)
                    context.onDataSent(QString("Невозможно градуировать датчик %1 выбранным ПГС")
                        .arg(context.baseAddr + deviceIndex), false);
            }
        }
        else
        {
            context.onDataSent(QString("Датчик %1 не найден ").arg(context.baseAddr + deviceIndex), false);
            state = 0;
        }
        return;
    }

    if (context.getState(deviceIndex).NoError)
        context.onDataSent("Отградуирован датчик " + QString::number(context.baseAddr + deviceIndex), true);
    else
        context.onDataSent("Ошибка подтверждения от датчика " + QString::number(context.baseAddr + deviceIndex), false);
    state = 0;
}
} // namespace app::ui::presenters
