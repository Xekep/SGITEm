#include "app/presentation/presenters/primarysettingswritepresenter.h"
#include "app/core/accesskeys.h"

#include <QLocale>

#include "domain/sgitemdata.h"

namespace app::ui::presenters
{
namespace
{
numeric::fixed toFixed(const QString& value)
{
    try
    {
        return numeric::fixed(value.toStdString());
    }
    catch (...)
    {
        return numeric::fixed(0);
    }
}

int toInt(const QString& value, bool* ok = nullptr)
{
    bool parseOk = false;
    const int parsed = QLocale::c().toInt(value, &parseOk);
    if (ok != nullptr)
        *ok = parseOk;
    return parsed;
}
} // namespace

PrimarySettingsWritePresenter::Result PrimarySettingsWritePresenter::Build(const Context& context)
{
    Result result{};
    result.primarySettings.flags = {};

    bool okAddr = false;
    const int parsedAddr = toInt(context.textAtRow(context.rowAddress), &okAddr);
    bool okSn = false;
    const int parsedSn = toInt(context.textAtRow(context.rowSerial), &okSn);
    bool okTp1 = false;
    const int parsedTp1 = toInt(context.textAtRow(context.rowTempThreshold1), &okTp1);
    bool okTp2 = false;
    const int parsedTp2 = toInt(context.textAtRow(context.rowTempThreshold2), &okTp2);

    if (!context.isRegistered)
    {
        result.primarySettings.Nnum = okAddr ? parsedAddr : 0;
        result.primarySettings.Valv = (context.valveIndex < 0) ? 1 : (context.valveIndex == 0);
        result.primarySettings.flags.Valve = true;
        return result;
    }

    if (context.hasKeyInfo(app::core::access_keys::kLifeCounter))
    {
        result.primarySettings.Livecnt = context.lifeCounterValue;
        result.primarySettings.flags.LiveCounter = true;
    }

    result.primarySettings.Valv = (context.valveIndex < 0) ? 1 : (context.valveIndex == 0);
    result.primarySettings.flags.Valve = true;
    result.primarySettings.Nnum = okAddr ? parsedAddr : 0;

    if (context.hasKeyInfo(app::core::access_keys::kSerialNumber))
    {
        result.primarySettings.Snum = okSn ? parsedSn : 0;
        result.primarySettings.flags.SerialNumber = true;
    }

    if (context.hasKeyInfo(app::core::access_keys::kThresholds))
    {
        result.primarySettings.P1 = toFixed(context.textAtRow(context.rowThreshold1));
        result.primarySettings.P2 = toFixed(context.textAtRow(context.rowThreshold2));
        result.primarySettings.Pr = toFixed(context.textAtRow(context.rowOverload));
        result.primarySettings.flags.Thresholds = true;
    }

    if (context.hasKeyInfo(app::core::access_keys::kTempThresholds))
    {
        result.primarySettings.tP1 = okTp1 ? parsedTp1 : 0;
        result.primarySettings.tP2 = okTp2 ? parsedTp2 : 0;
        result.primarySettings.flags.TempThresholds = true;
    }

    if (context.hasKeyInfo(app::core::access_keys::kSensorType))
    {
        result.primarySettings.Type.SensorType =
            (context.sensorIndex < 0 || context.sensorIndex == 0) ? FLAG_CH4_TYPE : FLAG_CO_TYPE;
        result.primarySettings.flags.SensorType = true;
    }

    if (context.hasKeyInfo(app::core::access_keys::kDeviceClass))
    {
        result.primarySettings.Type.DeviceClass =
            (context.classIndex == 1) ? FLAG_INDUSTRIAL : FLAG_DOMESTIC;
        result.primarySettings.flags.DeviceClass = true;
    }

    if (context.resetRequested &&
        context.hasKeyInfo(app::core::access_keys::kCalibration) &&
        context.hasKeyInfo(app::core::access_keys::kTempComp))
    {
        result.primarySettings.flags.ResetCalibration = true;
        result.primarySettings.flags.ResetTCompensation = true;
        result.primarySettings.flags.ResetCounters = true;
        result.primarySettings.flags.ResetTempCorr = true;
    }

    result.writeTempCompAfterPrimary = false;
    if (context.hasKeyInfo(app::core::access_keys::kTempComp) &&
        (context.sensorIndex < 0 || context.sensorIndex == 0) &&
        context.tempCompTableOk)
    {
        result.tempComp.temp1 = toInt(context.textAtRow(context.rowTCompTemp1));
        result.tempComp.temp2 = toInt(context.textAtRow(context.rowTCompTemp2));
        result.tempComp.temp3 = toInt(context.textAtRow(context.rowTCompTemp3));
        result.tempComp.tempC1 = toFixed(context.textAtRow(context.rowTCompCoeff1));
        result.tempComp.tempC2 = toFixed(context.textAtRow(context.rowTCompCoeff2));
        result.tempComp.tempC3 = toFixed(context.textAtRow(context.rowTCompCoeff3));
        result.tempComp.tempC4 = toFixed(context.textAtRow(context.rowTCompCoeff4));
        result.writeTempCompAfterPrimary = true;
    }

    return result;
}
} // namespace app::ui::presenters




