#ifndef APP_UI_TREND_TRENDPLOTSERIES_H
#define APP_UI_TREND_TRENDPLOTSERIES_H

#include <QPair>

#include "app/ui/trend/trendviewport.h"

namespace app::ui::trend
{
struct TrendVisibleSamples
{
    int firstIdx = -1;
    int lastIdx = -1;
    int visibleCount = 0;
    bool useMovingAverage = false;
    bool showPrimaryMarkers = false;
    int averageWindow = 3;
};

struct TrendSecondaryScale
{
    double minimum = 0.0;
    double maximum = 1.0;
    double tickStep = 0.25;
};

using TrendSeries = QVector<QPair<qint64, double>>;

TrendVisibleSamples ComputeVisibleSampleRange(const QVector<TrendSample>& samples, TrendTimeRange timeRange,
                                             qreal plotWidth);
TrendSeries BuildPlottedSeries(const QVector<TrendSample>& samples, const TrendVisibleSamples& range,
                               double TrendSample::*channel);
TrendSeries DecimateSeriesForPath(const TrendSeries& source, TrendTimeRange timeRange, qreal plotWidth);
TrendSecondaryScale ComputeSecondaryScale(const QVector<TrendSample>& samples, const TrendVisibleSamples& range,
                                         TrendTimeRange timeRange, const std::optional<TrendAxisSpec>& axisSpec);

double NiceLinearStep(double roughStep);
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDPLOTSERIES_H
