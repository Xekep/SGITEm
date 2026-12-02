#ifndef APP_UI_TREND_TRENDSTATISTICS_H
#define APP_UI_TREND_TRENDSTATISTICS_H

#include <array>

#include "app/ui/trend/trendviewport.h"

namespace app::ui::trend
{
class TrendStatistics
{
public:
    QString BuildHtml(const QVector<TrendSample>& samples, TrendTimeRange visible,
                      const TrendDisplaySpec& display, bool showSecondary, qint64 nowMs);

private:
    struct MetricBadge
    {
        QString previousText;
        qint64 highlightUntilMs = 0;

        QString Update(const QString& text, qint64 nowMs);
    };

    using ChannelBadges = std::array<MetricBadge, 7>;
    ChannelBadges primary_;
    ChannelBadges secondary_;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDSTATISTICS_H
