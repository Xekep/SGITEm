#include "app/presentation/presenters/settings/settingsreadpresenter.h"

#include "app/core/localenumeric.h"
#include "device/devicesession.h"
#include "protocol/model/sgitempayload.h"

namespace app::presentation::settings
{
namespace
{
void addValue(QVector<SettingsReadPresenter::RowValue>& out, int row, const QString& value)
{
    if (row >= 0)
        out.push_back({row, value});
}

QString fixedWithParseState(const protocol::model::SgitemData& data,
                            numeric::fixed value,
                            protocol::model::SgitemData::ParseError parseError)
{
    return data.HasParseError(parseError)
        ? QStringLiteral("NaN")
        : app::core::localenumeric::formatFixed(value, 4);
}
} // namespace

SettingsReadPresenter::Result SettingsReadPresenter::BuildNoData(const Context& context)
{
    Result result{};
    result.versionText = "n/a";

    addValue(result.values, context.rowVersion, "n/a");
    addValue(result.values, context.rowAddress, "0");
    addValue(result.values, context.rowSerial, "0");
    addValue(result.values, context.rowThreshold1, "0");
    addValue(result.values, context.rowThreshold2, "0");
    addValue(result.values, context.rowOverload, "0");
    addValue(result.values, context.rowTempThreshold1, "0");
    addValue(result.values, context.rowTempThreshold2, "0");
    addValue(result.values, context.rowTCompTemp1, QString::number(context.defaultTCompTemp1));
    addValue(result.values, context.rowTCompTemp2, QString::number(context.defaultTCompTemp2));
    addValue(result.values, context.rowTCompTemp3, QString::number(context.defaultTCompTemp3));
    addValue(result.values, context.rowTCompCoeff1, app::core::localenumeric::formatDouble(context.defaultTCompCoeff1, 'f', 3));
    addValue(result.values, context.rowTCompCoeff2, app::core::localenumeric::formatDouble(context.defaultTCompCoeff2, 'f', 3));
    addValue(result.values, context.rowTCompCoeff3, app::core::localenumeric::formatDouble(context.defaultTCompCoeff3, 'f', 3));
    addValue(result.values, context.rowTCompCoeff4, app::core::localenumeric::formatDouble(context.defaultTCompCoeff4, 'f', 3));

    return result;
}

SettingsReadPresenter::Result SettingsReadPresenter::BuildFromDevice(
    const Context& context,
    const protocol::model::SgitemData& data,
    const device::DeviceCapabilities& caps)
{
    Result result{};

    if (caps.supportsExtendedSystemInfo)
        result.versionText = QString("%1.%2.%3").arg(data.vMaj).arg(data.vMin).arg(data.vBuild);
    else
        result.versionText = QString("%1.%2 (limited)").arg(data.vMaj).arg(data.vMin);

    addValue(result.values, context.rowVersion, result.versionText);
    addValue(result.values, context.rowAddress, QString::number(data.Nnum));
    addValue(result.values, context.rowSerial, QString::number(data.Snum));
    addValue(result.values, context.rowThreshold1, fixedWithParseState(data, data.P1, protocol::model::SgitemData::ParseErrorP1));
    addValue(result.values, context.rowThreshold2, fixedWithParseState(data, data.P2, protocol::model::SgitemData::ParseErrorP2));
    addValue(result.values, context.rowOverload, fixedWithParseState(data, data.Pr, protocol::model::SgitemData::ParseErrorPr));

    result.sensorResource = data.Livecnt;

    if (context.hasValveCombo)
        result.valveIndex = data.Valv ? 0 : 1;
    if (context.hasClassCombo)
        result.classIndex = data.Type.DeviceClass == FLAG_DOMESTIC ? 0 : 1;
    if (context.hasSensorCombo)
        result.sensorIndex = data.Type.SensorType == FLAG_CO_TYPE ? 1 : 0;

    if (caps.supportsTempThresholds)
    {
        addValue(result.values, context.rowTempThreshold1, QString::number(data.tP1));
        addValue(result.values, context.rowTempThreshold2, QString::number(data.tP2));
    }
    else
    {
        addValue(result.values, context.rowTempThreshold1, QString::number(context.defaultTempThreshold1));
        addValue(result.values, context.rowTempThreshold2, QString::number(context.defaultTempThreshold2));
    }

    const bool methaneSelected = !context.hasSensorCombo || data.Type.SensorType != FLAG_CO_TYPE;
    const bool hasTempComp = caps.supportsTempCompWrite && !context.disableTempComp;
    if (methaneSelected)
    {
        if (hasTempComp)
        {
            addValue(result.values, context.rowTCompTemp1, QString::number(data.tcT0));
            addValue(result.values, context.rowTCompTemp2, QString::number(data.tcT1));
            addValue(result.values, context.rowTCompTemp3, QString::number(data.tcT2));
            addValue(result.values, context.rowTCompCoeff1, app::core::localenumeric::formatFixed(data.tcC0, 4));
            addValue(result.values, context.rowTCompCoeff2, app::core::localenumeric::formatFixed(data.tcC1, 4));
            addValue(result.values, context.rowTCompCoeff3, app::core::localenumeric::formatFixed(data.tcC2, 4));
            addValue(result.values, context.rowTCompCoeff4, app::core::localenumeric::formatFixed(data.tcC3, 4));
        }
        else
        {
            addValue(result.values, context.rowTCompTemp1, QString::number(context.defaultTCompTemp1));
            addValue(result.values, context.rowTCompTemp2, QString::number(context.defaultTCompTemp2));
            addValue(result.values, context.rowTCompTemp3, QString::number(context.defaultTCompTemp3));
            addValue(result.values, context.rowTCompCoeff1, app::core::localenumeric::formatDouble(context.defaultTCompCoeff1, 'f', 3));
            addValue(result.values, context.rowTCompCoeff2, app::core::localenumeric::formatDouble(context.defaultTCompCoeff2, 'f', 3));
            addValue(result.values, context.rowTCompCoeff3, app::core::localenumeric::formatDouble(context.defaultTCompCoeff3, 'f', 3));
            addValue(result.values, context.rowTCompCoeff4, app::core::localenumeric::formatDouble(context.defaultTCompCoeff4, 'f', 3));
        }
    }

    return result;
}
} // namespace app::presentation::settings




