#include "app/presentation/presenters/settings/settingstempcomppresenter.h"

#include <QLocale>

#include "domain/fixed.h"

namespace app::presentation::presenters
{
SettingsTempCompPresenter::Result SettingsTempCompPresenter::Evaluate(
    const Context& context)
{
    Result result{};
    if (!context.textAtRow)
        return result;

    auto parseInt0To127 = [&context](int row, bool* outOk = nullptr) -> int {
        bool ok = false;
        const int value = QLocale::c().toInt(context.textAtRow(row), &ok);
        ok = ok && value >= 0 && value <= 127;
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };
    auto parseFixedPositive = [&context](int row, bool* outOk = nullptr) -> numeric::fixed {
        bool ok = true;
        numeric::fixed value = 0;
        try
        {
            value = numeric::fixed(context.textAtRow(row).trimmed().toStdString());
            ok = value > numeric::fixed(0);
        }
        catch(...)
        {
            ok = false;
        }
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };

    bool okT1 = false;
    bool okT2 = false;
    bool okT3 = false;
    const int t1 = parseInt0To127(context.rowTCompTemp1, &okT1);
    const int t2 = parseInt0To127(context.rowTCompTemp2, &okT2);
    const int t3 = parseInt0To127(context.rowTCompTemp3, &okT3);
    result.tempOrderOk = okT1 && okT2 && okT3 && t1 < t2 && t2 < t3;
    if (!result.tempOrderOk)
    {
        result.invalidTempRows = {
            context.rowTCompTemp1,
            context.rowTCompTemp2,
            context.rowTCompTemp3
        };
    }

    bool okC1 = false;
    bool okC2 = false;
    bool okC3 = false;
    bool okC4 = false;
    parseFixedPositive(context.rowTCompCoeff1, &okC1);
    parseFixedPositive(context.rowTCompCoeff2, &okC2);
    parseFixedPositive(context.rowTCompCoeff3, &okC3);
    parseFixedPositive(context.rowTCompCoeff4, &okC4);
    result.coeffOk = okC1 && okC2 && okC3 && okC4;
    if (!result.coeffOk)
    {
        result.invalidCoeffRows = {
            context.rowTCompCoeff1,
            context.rowTCompCoeff2,
            context.rowTCompCoeff3,
            context.rowTCompCoeff4
        };
    }

    result.tempCompTableOk = result.tempOrderOk && result.coeffOk;
    return result;
}
} // namespace app::presentation::presenters


