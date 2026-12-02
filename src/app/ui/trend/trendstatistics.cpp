#include "app/ui/trend/trendstatistics.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "app/ui/trend/trendinfoformatter.h"

namespace app::ui::trend
{
namespace
{
struct ChannelStats
{
    double min = std::numeric_limits<double>::max();
    double max = std::numeric_limits<double>::lowest();
    double sum = 0.0;
    double sumOfSquares = 0.0;
    double first = 0.0;
    double last = 0.0;

    void Include(double value, bool firstSample)
    {
        min = std::min(min, value);
        max = std::max(max, value);
        sum += value;
        sumOfSquares += value * value;
        if (firstSample)
            first = value;
        last = value;
    }
};
} // namespace

QString TrendStatistics::MetricBadge::Update(const QString& text, qint64 nowMs)
{
    static constexpr qint64 kHighlightDurationMs = 1200;
    if (!previousText.isNull() && previousText != text)
        highlightUntilMs = nowMs + kHighlightDurationMs;
    previousText = text;
    return TrendInfoFormatter::BuildMetricBadgeHtml(text, highlightUntilMs > nowMs);
}

QString TrendStatistics::BuildHtml(const QVector<TrendSample>& samples, TrendTimeRange visible,
                                   const TrendDisplaySpec& display, bool showSecondary, qint64 nowMs)
{
    ChannelStats primary;
    ChannelStats secondary;
    int count = 0;
    qint64 firstTime = 0;
    qint64 lastTime = 0;
    for (const auto& sample : samples)
    {
        const qint64 time = sample.time.toMSecsSinceEpoch();
        if (!visible.Contains(time))
            continue;

        primary.Include(sample.concentration, count == 0);
        secondary.Include(sample.voltage, count == 0);
        if (count == 0)
            firstTime = time;
        lastTime = time;
        ++count;
    }

    if (count == 0)
    {
        primary_ = {};
        secondary_ = {};
        return TrendInfoFormatter::BuildEmptyStatsHtml(display, showSecondary);
    }

    const auto buildRow = [&](const ChannelStats& stats, ChannelBadges& badges, const TrendChannelSpec& channel) {
        const auto format = [&](double value) {
            return QStringLiteral("%1 %2").arg(value, 0, 'f', 3).arg(channel.units);
        };
        const double average = stats.sum / count;
        const double stddev = std::sqrt(std::max(0.0, (stats.sumOfSquares / count) - (average * average)));
        QString deltaText = QStringLiteral("-");
        QString rateText = QStringLiteral("-");
        if (lastTime > firstTime)
        {
            const double delta = stats.last - stats.first;
            const double minutes = static_cast<double>(lastTime - firstTime) / 60000.0;
            deltaText = format(delta);
            if (minutes > 1e-9)
                rateText = format(delta / minutes) + QStringLiteral("/min");
        }
        return TrendInfoFormatter::BuildMetricRowHtml(channel,
            badges[0].Update(format(stats.min), nowMs),
            badges[1].Update(format(stats.max), nowMs),
            badges[2].Update(format(average), nowMs),
            badges[3].Update(format(stats.max - stats.min), nowMs),
            badges[4].Update(deltaText, nowMs),
            badges[5].Update(rateText, nowMs),
            badges[6].Update(format(stddev), nowMs));
    };

    const QString primaryRow = buildRow(primary, primary_, display.primary);
    const QString secondaryRow = showSecondary ? buildRow(secondary, secondary_, display.secondary) : QString();
    return TrendInfoFormatter::BuildStatsTableHtml(primaryRow, secondaryRow);
}
} // namespace app::ui::trend
