#ifndef APP_UI_TREND_TRENDTYPES_H
#define APP_UI_TREND_TRENDTYPES_H

#include <QDateTime>
#include <QString>

namespace app::ui::trend
{
struct TrendChannelSpec
{
    QString label;
    QString units;
};

struct TrendDisplaySpec
{
    TrendChannelSpec primary;
    TrendChannelSpec secondary;
};

struct TrendSample
{
    QDateTime time;
    double concentration = 0.0;
    double voltage = 0.0;
};

enum class TrendEventCategory
{
    General = 0,
    GasThreshold,
    TemperatureThreshold,
    ValveState,
    Communication,
    Service,
    Sensor
};

struct TrendEventPoint
{
    QDateTime time;
    double concentration = 0.0;
    QString text;
    int thresholdLevel = 0;
    TrendEventCategory category = TrendEventCategory::General;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDTYPES_H
