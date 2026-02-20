#include "app/presentation/presenters/primarysettingsvalidationpresenter.h"

#include <QLocale>

#include "domain/fixed.h"

namespace app::ui::presenters
{
namespace
{
int parseIntInRange(const PrimarySettingsValidationPresenter::Context& context,
                    int row,
                    int min,
                    int max,
                    bool* outOk = nullptr)
{
    bool ok = false;
    const int value = QLocale::c().toInt(context.textAtRow(row), &ok);
    ok = ok && value >= min && value <= max;
    context.setRowColor(row, ok ? context.normalColor : context.errorColor);
    if (outOk != nullptr)
        *outOk = ok;
    return value;
}

numeric::fixed parseFixedNonNegative(const PrimarySettingsValidationPresenter::Context& context,
                                     int row,
                                     bool* outOk = nullptr)
{
    bool ok = true;
    numeric::fixed value = 0;
    try
    {
        value = numeric::fixed(context.textAtRow(row).toStdString());
        ok = value >= 0;
    }
    catch(...)
    {
        ok = false;
    }
    context.setRowColor(row, ok ? context.normalColor : context.errorColor);
    if (outOk != nullptr)
        *outOk = ok;
    return value;
}
} // namespace

PrimarySettingsValidationPresenter::Result PrimarySettingsValidationPresenter::Evaluate(
    const Context& context)
{
    Result result{};
    if (!context.textAtRow || !context.setRowColor)
        return result;

    if (!context.isRegistered)
    {
        bool okAddrOnly = false;
        parseIntInRange(context, context.rowAddress, 0, 247, &okAddrOnly);
        context.setRowColor(context.rowValveMode, context.normalColor);
        result.settingsTableOk = okAddrOnly && context.valveValid;
        result.tempCompTableOk = true;
        return result;
    }

    bool ok = true;

    bool okAddr = false;
    parseIntInRange(context, context.rowAddress, 0, 247, &okAddr);
    ok &= okAddr;

    if (context.hasSerialNumberAccess)
    {
        bool okSn = false;
        parseIntInRange(context, context.rowSerial, 0, 65535, &okSn);
        ok &= okSn;
    }
    else
    {
        context.setRowColor(context.rowSerial, context.normalColor);
    }

    if (context.hasThresholdsAccess)
    {
        bool okP1 = false;
        bool okP2 = false;
        bool okPr = false;
        const numeric::fixed p1 = parseFixedNonNegative(context, context.rowThreshold1, &okP1);
        const numeric::fixed p2 = parseFixedNonNegative(context, context.rowThreshold2, &okP2);
        const numeric::fixed pr = parseFixedNonNegative(context, context.rowOverload, &okPr);
        const bool monotonic = okP1 && okP2 && okPr && p1 < p2 && p2 < pr;
        if (!monotonic)
        {
            context.setRowColor(context.rowThreshold1, context.errorColor);
            context.setRowColor(context.rowThreshold2, context.errorColor);
            context.setRowColor(context.rowOverload, context.errorColor);
        }
        ok &= monotonic;
    }
    else
    {
        context.setRowColor(context.rowThreshold1, context.normalColor);
        context.setRowColor(context.rowThreshold2, context.normalColor);
        context.setRowColor(context.rowOverload, context.normalColor);
    }

    ok &= context.valveValid;
    if (context.hasDeviceClassAccess)
        ok &= context.classValid;
    if (context.hasSensorTypeAccess)
        ok &= context.sensorValid;

    if (context.methaneSelected && context.hasTempThresholdsAccess)
    {
        bool okT1 = false;
        bool okT2 = false;
        const int t1 = parseIntInRange(context, context.rowTempThreshold1, -127, 127, &okT1);
        const int t2 = parseIntInRange(context, context.rowTempThreshold2, -127, 127, &okT2);
        const bool tempThresholdOk = okT1 && okT2 && t1 < t2;
        if (!tempThresholdOk)
        {
            context.setRowColor(context.rowTempThreshold1, context.errorColor);
            context.setRowColor(context.rowTempThreshold2, context.errorColor);
        }
        ok &= tempThresholdOk;
    }
    else
    {
        context.setRowColor(context.rowTempThreshold1, context.normalColor);
        context.setRowColor(context.rowTempThreshold2, context.normalColor);
    }

    if (context.methaneSelected && context.hasTempCompAccess)
    {
        bool okTcT1 = false;
        bool okTcT2 = false;
        bool okTcT3 = false;
        const int tcT1 = parseIntInRange(context, context.rowTCompTemp1, 0, 127, &okTcT1);
        const int tcT2 = parseIntInRange(context, context.rowTCompTemp2, 0, 127, &okTcT2);
        const int tcT3 = parseIntInRange(context, context.rowTCompTemp3, 0, 127, &okTcT3);

        bool okC1 = false;
        bool okC2 = false;
        bool okC3 = false;
        bool okC4 = false;
        const numeric::fixed c1 = parseFixedNonNegative(context, context.rowTCompCoeff1, &okC1);
        const numeric::fixed c2 = parseFixedNonNegative(context, context.rowTCompCoeff2, &okC2);
        const numeric::fixed c3 = parseFixedNonNegative(context, context.rowTCompCoeff3, &okC3);
        const numeric::fixed c4 = parseFixedNonNegative(context, context.rowTCompCoeff4, &okC4);
        const bool tOk = okTcT1 && okTcT2 && okTcT3 && tcT1 < tcT2 && tcT2 < tcT3;
        const bool cOk = okC1 && okC2 && okC3 && okC4 &&
                         c1 > numeric::fixed(0) &&
                         c2 > numeric::fixed(0) &&
                         c3 > numeric::fixed(0) &&
                         c4 > numeric::fixed(0);
        result.tempCompTableOk = tOk && cOk;
        if (!tOk)
        {
            context.setRowColor(context.rowTCompTemp1, context.errorColor);
            context.setRowColor(context.rowTCompTemp2, context.errorColor);
            context.setRowColor(context.rowTCompTemp3, context.errorColor);
        }
        if (!cOk)
        {
            context.setRowColor(context.rowTCompCoeff1, context.errorColor);
            context.setRowColor(context.rowTCompCoeff2, context.errorColor);
            context.setRowColor(context.rowTCompCoeff3, context.errorColor);
            context.setRowColor(context.rowTCompCoeff4, context.errorColor);
        }
        ok &= result.tempCompTableOk;
    }
    else
    {
        result.tempCompTableOk = true;
        context.setRowColor(context.rowTCompTemp1, context.normalColor);
        context.setRowColor(context.rowTCompTemp2, context.normalColor);
        context.setRowColor(context.rowTCompTemp3, context.normalColor);
        context.setRowColor(context.rowTCompCoeff1, context.normalColor);
        context.setRowColor(context.rowTCompCoeff2, context.normalColor);
        context.setRowColor(context.rowTCompCoeff3, context.normalColor);
        context.setRowColor(context.rowTCompCoeff4, context.normalColor);
    }

    result.settingsTableOk = ok;
    return result;
}
} // namespace app::ui::presenters
