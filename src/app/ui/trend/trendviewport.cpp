#include "app/ui/trend/trendviewport.h"

#include <algorithm>
#include <cmath>

namespace app::ui::trend
{
void TrendViewport::UpdateDataBounds(const QVector<TrendSample>& samples)
{
    if (samples.isEmpty())
        return;

    data_ = {samples.front().time.toMSecsSinceEpoch(), samples.back().time.toMSecsSinceEpoch()};
    for (const auto& sample : samples)
    {
        const qint64 timeMs = sample.time.toMSecsSinceEpoch();
        data_.startMs = std::min(data_.startMs, timeMs);
        data_.endMs = std::max(data_.endMs, timeMs);
    }
    if (data_.Span() == 0)
        data_.endMs += 1000;

    if (!initialized_)
    {
        initialized_ = true;
        followLatest_ = true;
    }
    if (followLatest_)
        RestoreLatestWindow();

    if (visible_.endMs > data_.endMs)
    {
        const qint64 span = std::max(kMinWindowMs, visible_.Span());
        visible_ = {data_.endMs - span, data_.endMs};
    }
    if (visible_.Span() <= 0)
        visible_.endMs = visible_.startMs + kMinWindowMs;
}

void TrendViewport::BeginPan()
{
    followLatest_ = false;
    panRemainderMs_ = 0.0;
}

void TrendViewport::Pan(double deltaPixels, double plotWidth)
{
    if (visible_.Span() <= 0 || plotWidth <= 1.0)
        return;

    panRemainderMs_ += -deltaPixels * (static_cast<double>(visible_.Span()) / plotWidth);
    const auto shift = static_cast<qint64>(std::llround(panRemainderMs_));
    if (shift == 0)
        return;

    panRemainderMs_ -= static_cast<double>(shift);
    visible_.startMs += shift;
    visible_.endMs += shift;
    if (visible_.startMs < data_.startMs)
    {
        const qint64 correction = data_.startMs - visible_.startMs;
        visible_.startMs += correction;
        visible_.endMs += correction;
    }
    if (visible_.endMs > data_.endMs)
    {
        const qint64 correction = visible_.endMs - data_.endMs;
        visible_.startMs -= correction;
        visible_.endMs -= correction;
    }
}

void TrendViewport::Zoom(qint64 spanReductionMs, double anchorRatio)
{
    const qint64 span = visible_.Span();
    if (span <= 0)
        return;

    const qint64 newSpan = std::clamp(span - spanReductionMs, kMinWindowMs, kMaxWindowMs);
    const double ratio = std::clamp(anchorRatio, 0.0, 1.0);
    const qint64 anchor = visible_.startMs + static_cast<qint64>(std::llround(static_cast<double>(span) * ratio));
    qint64 newStart = anchor - static_cast<qint64>(std::llround(static_cast<double>(newSpan) * ratio));
    const qint64 newEnd = std::min(newStart + newSpan, data_.endMs);
    newStart = newEnd - newSpan;

    visible_ = {newStart, newEnd};
    followLatest_ = data_.endMs - visible_.endMs <= std::max<qint64>(1000, newSpan / 50);
}

void TrendViewport::FollowLatest()
{
    followLatest_ = true;
}

void TrendViewport::RestoreLatestWindow()
{
    const qint64 span = std::clamp(visible_.Span(), kMinWindowMs, kMaxWindowMs);
    visible_ = {data_.endMs - span, data_.endMs};
    FollowLatest();
}
} // namespace app::ui::trend
