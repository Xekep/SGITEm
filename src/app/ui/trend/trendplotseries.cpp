#include "app/ui/trend/trendplotseries.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>

namespace app::ui::trend
{
double NiceLinearStep(double roughStep)
{
    if (roughStep <= 0.0)
        return 1.0;

    const double exponent = std::pow(10.0, std::floor(std::log10(roughStep)));
    const double fraction = roughStep / exponent;
    double niceFraction = 1.0;
    if (fraction <= 1.0)
        niceFraction = 1.0;
    else if (fraction <= 2.0)
        niceFraction = 2.0;
    else if (fraction <= 5.0)
        niceFraction = 5.0;
    else
        niceFraction = 10.0;
    return niceFraction * exponent;
}

TrendVisibleSamples ComputeVisibleSampleRange(const QVector<TrendSample>& samples, TrendTimeRange timeRange,
                                             qreal plotWidth)
{
    TrendVisibleSamples range;
    const int sampleCount = static_cast<int>(samples.size());
    for(int i = 0; i < sampleCount; ++i)
    {
        const qint64 t = samples.at(i).time.toMSecsSinceEpoch();
        if(t >= timeRange.startMs && range.firstIdx == -1)
            range.firstIdx = i;
        if(t <= timeRange.endMs)
            range.lastIdx = i;
    }

    if(range.firstIdx == -1)
    {
        if(sampleCount > 0 && samples.front().time.toMSecsSinceEpoch() > timeRange.endMs)
        {
            range.firstIdx = 0;
            range.lastIdx = std::min(1, sampleCount - 1);
        }
        else if(sampleCount > 0)
        {
            range.firstIdx = std::max(0, sampleCount - 2);
            range.lastIdx = sampleCount - 1;
        }
    }
    else
    {
        range.firstIdx = std::max(0, range.firstIdx - 1);
        range.lastIdx = std::min(sampleCount - 1, range.lastIdx + 1);
    }

    for(int i = range.firstIdx; i >= 0 && i <= range.lastIdx; ++i)
    {
        const qint64 t = samples.at(i).time.toMSecsSinceEpoch();
        if(t >= timeRange.startMs && t <= timeRange.endMs)
            ++range.visibleCount;
    }

    const double zoomFactorX = static_cast<double>(std::max<qint64>(1, timeRange.Span())) / static_cast<double>(TrendViewport::kMinWindowMs);
    range.useMovingAverage = (zoomFactorX > 1.0) && (range.visibleCount > 8);
    const int maxPrimaryMarkers = std::max(80, static_cast<int>(std::floor(plotWidth * 0.75)));
    range.showPrimaryMarkers = !range.useMovingAverage && (range.visibleCount <= maxPrimaryMarkers);
    range.averageWindow = std::clamp(static_cast<int>(std::lround(zoomFactorX * 2.0)), 3, 60);
    return range;
}

TrendSeries BuildPlottedSeries(const QVector<TrendSample>& samples, const TrendVisibleSamples& range,
                               double TrendSample::*channel)
{
    std::deque<double> averageBuf;
    double averageSum = 0.0;
    TrendSeries plottedSeries;
    plottedSeries.reserve(std::max(0, range.lastIdx - range.firstIdx + 1));
    for(int i = range.firstIdx; i >= 0 && i <= range.lastIdx; ++i)
    {
        const auto& sample = samples.at(i);
        const double sourceValue = sample.*channel;
        double yValue = sourceValue;
        if(range.useMovingAverage)
        {
            averageBuf.push_back(sourceValue);
            averageSum += sourceValue;
            if(static_cast<int>(averageBuf.size()) > range.averageWindow)
            {
                averageSum -= averageBuf.front();
                averageBuf.pop_front();
            }
            yValue = averageSum / static_cast<double>(averageBuf.size());
        }
        const qint64 sampleMs = sample.time.toMSecsSinceEpoch();
        plottedSeries.push_back({sampleMs, yValue});
    }
    return plottedSeries;
}

TrendSeries DecimateSeriesForPath(const TrendSeries& source, TrendTimeRange timeRange, qreal plotWidth)
{
    const int widthBuckets = std::max(1, static_cast<int>(std::floor(plotWidth)));
    if(source.size() <= widthBuckets * 6)
        return source;

    const qint64 visibleSpanMs = std::max<qint64>(1, timeRange.Span());
    struct BucketState
    {
        bool hasValue = false;
        QPair<qint64, double> first;
        QPair<qint64, double> last;
        QPair<qint64, double> minY;
        QPair<qint64, double> maxY;
    };

    BucketState bucket;
    int currentBucket = -1;
    TrendSeries result;
    result.reserve(widthBuckets * 4);

    auto flushBucket = [&]() {
        if(!bucket.hasValue)
            return;

        QVector<QPair<qint64, double>> points;
        points.reserve(4);
        points.push_back(bucket.first);
        points.push_back(bucket.minY);
        points.push_back(bucket.maxY);
        points.push_back(bucket.last);

        std::sort(points.begin(), points.end(), [](const auto& lhs, const auto& rhs) {
            if(lhs.first != rhs.first)
                return lhs.first < rhs.first;
            return lhs.second < rhs.second;
        });

        for(const auto& point : points)
        {
            if(!result.isEmpty() && result.back().first == point.first
               && std::abs(result.back().second - point.second) < 1e-12)
            {
                continue;
            }
            result.push_back(point);
        }

        bucket = BucketState{};
    };

    for(const auto& point : source)
    {
        const double normalizedX = static_cast<double>(point.first - timeRange.startMs) / static_cast<double>(visibleSpanMs);
        int bucketIndex = static_cast<int>(normalizedX * static_cast<double>(widthBuckets));
        bucketIndex = std::clamp(bucketIndex, 0, widthBuckets - 1);

        if(currentBucket != bucketIndex)
        {
            flushBucket();
            currentBucket = bucketIndex;
            bucket.hasValue = true;
            bucket.first = point;
            bucket.last = point;
            bucket.minY = point;
            bucket.maxY = point;
            continue;
        }

        if(!bucket.hasValue)
        {
            bucket.hasValue = true;
            bucket.first = point;
            bucket.last = point;
            bucket.minY = point;
            bucket.maxY = point;
            continue;
        }

        bucket.last = point;
        if(point.second < bucket.minY.second)
            bucket.minY = point;
        if(point.second > bucket.maxY.second)
            bucket.maxY = point;
    }
    flushBucket();

    if(result.size() < 2 && source.size() >= 2)
    {
        result.clear();
        result.push_back(source.front());
        result.push_back(source.back());
    }
    return result;
}

TrendSecondaryScale ComputeSecondaryScale(const QVector<TrendSample>& samples, const TrendVisibleSamples& range,
                                         TrendTimeRange timeRange, const std::optional<TrendAxisSpec>& axisSpec)
{
    double secondaryMinVisible = std::numeric_limits<double>::max();
    double secondaryMaxVisible = std::numeric_limits<double>::lowest();
    bool haveSecondary = false;
    double secondaryAxisTickStep = 0.25;
    const std::optional<double> axisMinimum = axisSpec.has_value() ? axisSpec->minimum : std::nullopt;
    const std::optional<double> axisMaximum = axisSpec.has_value() ? axisSpec->maximum : std::nullopt;
    for(int i = range.firstIdx; i >= 0 && i <= range.lastIdx; ++i)
    {
        const auto& sample = samples.at(i);
        const qint64 t = sample.time.toMSecsSinceEpoch();
        if(t < timeRange.startMs || t > timeRange.endMs)
            continue;
        double secondaryValue = sample.voltage;
        if (axisMinimum.has_value())
            secondaryValue = std::max(secondaryValue, *axisMinimum);
        if (axisMaximum.has_value())
            secondaryValue = std::min(secondaryValue, *axisMaximum);
        if(!haveSecondary)
        {
            secondaryMinVisible = secondaryMaxVisible = secondaryValue;
            haveSecondary = true;
        }
        else
        {
            secondaryMinVisible = std::min(secondaryMinVisible, secondaryValue);
            secondaryMaxVisible = std::max(secondaryMaxVisible, secondaryValue);
        }
    }

    double secondaryMin = axisMinimum.value_or(0.0);
    double secondaryMax = axisMaximum.value_or(1.0);
    if(haveSecondary)
    {
        const double preferredTickStep = (axisSpec.has_value() && axisSpec->preferredTickStep > 0.0)
            ? axisSpec->preferredTickStep
            : NiceLinearStep(std::max(0.05, secondaryMaxVisible - secondaryMinVisible) / 4.0);
        secondaryAxisTickStep = preferredTickStep;
        const double minimumSpan = (axisSpec.has_value() && axisSpec->minimumSpan > 0.0)
            ? axisSpec->minimumSpan
            : std::max(preferredTickStep, std::max(0.05, secondaryMaxVisible - secondaryMinVisible) * 0.75);
        const double visibleSpan = std::max(0.01, secondaryMaxVisible - secondaryMinVisible);
        const double paddedSpan = std::max(minimumSpan, visibleSpan * 1.8);
        const double center = (secondaryMinVisible + secondaryMaxVisible) * 0.5;

        secondaryMin = center - paddedSpan * 0.5;
        secondaryMax = center + paddedSpan * 0.5;

        if (axisMinimum.has_value() && secondaryMin < *axisMinimum)
        {
            secondaryMax += (*axisMinimum - secondaryMin);
            secondaryMin = *axisMinimum;
        }
        if (axisMaximum.has_value() && secondaryMax > *axisMaximum)
        {
            secondaryMin -= (secondaryMax - *axisMaximum);
            secondaryMax = *axisMaximum;
        }

        if (axisMinimum.has_value())
            secondaryMin = std::max(secondaryMin, *axisMinimum);
        if (axisMaximum.has_value())
            secondaryMax = std::min(secondaryMax, *axisMaximum);

        secondaryMin = std::floor(secondaryMin / preferredTickStep) * preferredTickStep;
        secondaryMax = std::ceil(secondaryMax / preferredTickStep) * preferredTickStep;

        if (axisMinimum.has_value())
            secondaryMin = std::max(secondaryMin, *axisMinimum);
        if (axisMaximum.has_value())
            secondaryMax = std::min(secondaryMax, *axisMaximum);

        if((secondaryMax - secondaryMin) < minimumSpan)
        {
            const double axisCenter = (secondaryMax + secondaryMin) * 0.5;
            secondaryMin = axisCenter - minimumSpan * 0.5;
            secondaryMax = axisCenter + minimumSpan * 0.5;
            if (axisMinimum.has_value() && secondaryMin < *axisMinimum)
            {
                secondaryMax += (*axisMinimum - secondaryMin);
                secondaryMin = *axisMinimum;
            }
            if (axisMaximum.has_value() && secondaryMax > *axisMaximum)
            {
                secondaryMin -= (secondaryMax - *axisMaximum);
                secondaryMax = *axisMaximum;
            }
        }
    }

    return {secondaryMin, secondaryMax, secondaryAxisTickStep};
}
} // namespace app::ui::trend
