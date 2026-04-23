#include "app/presentation/presenters/settings/settingswritepresenter.h"

#include "app/core/localenumeric.h"

namespace app::presentation::settings
{
namespace
{
int parseIntValue(const SettingsWritePresenter::Context& context, int row, bool* ok = nullptr)
{
    int value = 0;
    const bool parseOk = app::core::localenumeric::tryParseInt(context.textAtRow(row), &value);
    if (ok != nullptr)
        *ok = parseOk;
    return value;
}

numeric::fixed parseFixedValue(const SettingsWritePresenter::Context& context, int row)
{
    numeric::fixed value = 0;
    return app::core::localenumeric::tryParseFixed(context.textAtRow(row), &value) ? value : numeric::fixed(0);
}
} // namespace

SettingsWritePresenter::Result SettingsWritePresenter::Build(const Context& context)
{
    Result result{};
    result.primarySettings.flags = {};

    bool okAddr = false;
    const int parsedAddr = parseIntValue(context, context.rowAddress, &okAddr);
    bool okSn = false;
    const int parsedSn = parseIntValue(context, context.rowSerial, &okSn);
    bool okTp1 = false;
    const int parsedTp1 = parseIntValue(context, context.rowTempThreshold1, &okTp1);
    bool okTp2 = false;
    const int parsedTp2 = parseIntValue(context, context.rowTempThreshold2, &okTp2);

    result.primarySettings.Nnum = okAddr ? parsedAddr : 0;
    result.primarySettings.Valv = context.valveValue;
    result.primarySettings.flags.Valve = true;

    if (!context.isRegistered)
        return result;

    if (context.hasSensorResourceAccess)
    {
        result.primarySettings.Livecnt = context.sensorResourceValue;
        result.primarySettings.flags.LiveCounter = true;
    }

    if (context.hasSerialNumberAccess)
    {
        result.primarySettings.Snum = okSn ? parsedSn : 0;
        result.primarySettings.flags.SerialNumber = true;
    }

    if (context.hasThresholdsAccess)
    {
        result.primarySettings.P1 = parseFixedValue(context, context.rowThreshold1);
        result.primarySettings.P2 = parseFixedValue(context, context.rowThreshold2);
        result.primarySettings.Pr = parseFixedValue(context, context.rowOverload);
        result.primarySettings.flags.Thresholds = true;
    }

    if (context.hasTempThresholdsAccess)
    {
        result.primarySettings.tP1 = okTp1 ? parsedTp1 : 0;
        result.primarySettings.tP2 = okTp2 ? parsedTp2 : 0;
        result.primarySettings.flags.TempThresholds = true;
    }

    if (context.hasSensorTypeAccess)
    {
        result.primarySettings.Type.SensorType = context.sensorTypeValue;
        result.primarySettings.flags.SensorType = true;
    }

    if (context.hasDeviceClassAccess)
    {
        result.primarySettings.Type.DeviceClass = context.deviceClassValue;
        result.primarySettings.flags.DeviceClass = true;
    }

    if (context.resetRequested && context.canResetCalibration)
    {
        result.primarySettings.flags.ResetCalibration = true;
        result.primarySettings.flags.ResetTCompensation = true;
        result.primarySettings.flags.ResetCounters = true;
        result.primarySettings.flags.ResetTempCorr = true;
    }

    if (context.hasTempCompAccess && context.methaneSelected && context.tempCompTableOk)
    {
        result.tempComp.temp1 = parseIntValue(context, context.rowTCompTemp1);
        result.tempComp.temp2 = parseIntValue(context, context.rowTCompTemp2);
        result.tempComp.temp3 = parseIntValue(context, context.rowTCompTemp3);
        result.tempComp.tempC1 = parseFixedValue(context, context.rowTCompCoeff1);
        result.tempComp.tempC2 = parseFixedValue(context, context.rowTCompCoeff2);
        result.tempComp.tempC3 = parseFixedValue(context, context.rowTCompCoeff3);
        result.tempComp.tempC4 = parseFixedValue(context, context.rowTCompCoeff4);
        result.writeTempCompAfterPrimary = true;
    }

    return result;
}
} // namespace app::presentation::settings



