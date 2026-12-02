#ifndef APP_UI_TREND_TRENDVIEWPORT_H
#define APP_UI_TREND_TRENDVIEWPORT_H

#include <QVector>

#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{
struct TrendTimeRange
{
    qint64 startMs = 0;
    qint64 endMs = 0;

    qint64 Span() const { return endMs - startMs; }
    bool Contains(qint64 timeMs) const { return timeMs >= startMs && timeMs <= endMs; }
};

class TrendViewport
{
public:
    static constexpr qint64 kMinWindowMs = 30 * 1000;

    void UpdateDataBounds(const QVector<TrendSample>& samples);
    void BeginPan();
    void Pan(double deltaPixels, double plotWidth);
    void Zoom(qint64 spanReductionMs, double anchorRatio);
    void FollowLatest();
    void RestoreLatestWindow();

    TrendTimeRange VisibleRange() const { return visible_; }
    qint64 DataStartMs() const { return data_.startMs; }
    bool IsInitialized() const { return initialized_; }
    bool IsFollowingLatest() const { return followLatest_; }

private:
    static constexpr qint64 kMaxWindowMs = 60 * 60 * 1000;

    TrendTimeRange data_;
    TrendTimeRange visible_;
    bool initialized_ = false;
    bool followLatest_ = true;
    double panRemainderMs_ = 0.0;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDVIEWPORT_H
