#include "app/ui/trend/trendruler.h"

#include <QPainter>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>

#include "app/core/utf8text.h"
#include "app/ui/trend/trendinfoformatter.h"

namespace app::ui::trend
{
namespace
{
std::optional<double> Interpolate(const QVector<QPair<qint64, double>>& series, qint64 targetTime)
{
    if (series.isEmpty())
        return std::nullopt;

    const auto it = std::lower_bound(series.begin(), series.end(), targetTime,
                                     [](const auto& point, qint64 value) { return point.first < value; });
    if (it == series.begin())
        return it->second;
    if (it == series.end())
        return series.back().second;

    const auto& right = *it;
    const auto& left = *std::prev(it);
    if (right.first == left.first)
        return right.second;

    const double alpha = static_cast<double>(targetTime - left.first) / static_cast<double>(right.first - left.first);
    return left.second + (right.second - left.second) * std::clamp(alpha, 0.0, 1.0);
}

void DrawMarker(QPainter& painter, const QPointF& point, const QRectF& area,
                const QColor& color, const QString& label)
{
    const qreal x = point.x();
    painter.setPen(QPen(color, 1, Qt::DashLine));
    painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));

    painter.setPen(QPen(color.darker(135), 2));
    painter.setBrush(Qt::white);
    painter.drawEllipse(point, 4.0, 4.0);

    const QRectF labelRect(x - 14.0, area.top() + 6.0, 28.0, 18.0);
    painter.fillRect(labelRect.adjusted(-2.0, 0.0, 2.0, 0.0), QColor(255, 255, 255, 225));
    painter.setPen(QPen(color.darker(150), 1));
    painter.drawText(labelRect, Qt::AlignCenter, label);
}
} // namespace

QPointF TrendPlotCoordinates::Project(qint64 timeMs, double yValue) const
{
    const double x = area.left() + (static_cast<double>(timeMs - time.startMs) / time.Span()) * area.width();
    const double y = area.bottom() - ((yValue - minY) / (maxY - minY)) * area.height();
    return {x, y};
}

std::optional<TrendRulerPoint> TrendRuler::PickPoint(const QVector<TrendSample>& samples,
                                                   const QVector<QPair<qint64, double>>& primarySeries,
                                                   const QVector<QPair<qint64, double>>& secondarySeries,
                                                   const QRectF& area, TrendTimeRange time,
                                                   const QPointF& cursor)
{
    if (samples.isEmpty() || area.isEmpty() || time.Span() <= 0)
        return std::nullopt;

    const double ratio = std::clamp((cursor.x() - area.left()) / area.width(), 0.0, 1.0);
    const qint64 targetTime = time.startMs + static_cast<qint64>(std::llround(ratio * time.Span()));
    auto it = std::lower_bound(samples.begin(), samples.end(), targetTime, [](const auto& sample, qint64 value) {
        return sample.time.toMSecsSinceEpoch() < value;
    });
    if (it == samples.end())
        --it;
    else if (it != samples.begin())
    {
        const auto left = std::prev(it);
        const qint64 leftDistance = targetTime - left->time.toMSecsSinceEpoch();
        const qint64 rightDistance = it->time.toMSecsSinceEpoch() - targetTime;
        if (leftDistance <= rightDistance)
            it = left;
    }

    const qint64 timeMs = it->time.toMSecsSinceEpoch();
    return TrendRulerPoint{it->time, Interpolate(primarySeries, timeMs).value_or(it->concentration),
                           Interpolate(secondarySeries, timeMs).value_or(it->voltage)};
}

std::optional<TrendRuler::Handle> TrendRuler::HitTest(const QPointF& cursor, const TrendPlotCoordinates& plot) const
{
    if (!plot.area.contains(cursor) || plot.time.Span() <= 0 || std::abs(plot.maxY - plot.minY) < 1e-12)
        return std::nullopt;

    const auto distanceToHandle = [&](const std::optional<TrendRulerPoint>& point) {
        if (!point.has_value())
            return std::numeric_limits<double>::max();

        const qreal x = plot.Project(point->TimeMs(), point->primaryValue).x();
        return std::abs(x - cursor.x());
    };
    const double distanceA = distanceToHandle(pointA_);
    const double distanceB = distanceToHandle(pointB_);
    static constexpr double kHitRadiusPx = 8.0;
    if (std::min(distanceA, distanceB) > kHitRadiusPx)
        return std::nullopt;
    return distanceA <= distanceB ? Handle::A : Handle::B;
}

void TrendRuler::Place(Handle handle, const TrendRulerPoint& point)
{
    (handle == Handle::A ? pointA_ : pointB_) = point;
}

void TrendRuler::PlaceNearest(const TrendRulerPoint& point)
{
    if (!pointA_)
        Place(Handle::A, point);
    else if (!pointB_)
        Place(Handle::B, point);
    else
    {
        const qint64 distanceA = std::llabs(pointA_->TimeMs() - point.TimeMs());
        const qint64 distanceB = std::llabs(pointB_->TimeMs() - point.TimeMs());
        Place(distanceA <= distanceB ? Handle::A : Handle::B, point);
    }
}

bool TrendRuler::HasPoints() const
{
    return pointA_.has_value() || pointB_.has_value();
}

void TrendRuler::Clear()
{
    pointA_.reset();
    pointB_.reset();
}

QString TrendRuler::Readout(const TrendDisplaySpec& display, bool showSecondary) const
{
    if (!HasPoints())
        return TrendInfoFormatter::BuildRulerHintHtml();
    if (!pointA_ || !pointB_)
        return app::core::utf8::u8s(u8"<span style='color:#4b5563;'>A/B-линейка: выберите вторую точку.</span>");

    return TrendInfoFormatter::BuildRulerHtml(pointA_->time, pointA_->primaryValue, pointA_->secondaryValue,
                                             pointB_->time, pointB_->primaryValue, pointB_->secondaryValue,
                                             display, showSecondary);
}

void TrendRuler::Draw(QPainter& painter, const TrendPlotCoordinates& plot) const
{
    if (pointA_ && pointB_)
    {
        const qreal ax = plot.Project(pointA_->TimeMs(), pointA_->primaryValue).x();
        const qreal bx = plot.Project(pointB_->TimeMs(), pointB_->primaryValue).x();
        const QRectF band(std::min(ax, bx), plot.area.top(), std::abs(bx - ax), plot.area.height());
        painter.fillRect(band, QColor(245, 197, 24, 22));
    }
    if (pointA_)
        DrawMarker(painter, plot.Project(pointA_->TimeMs(), pointA_->primaryValue), plot.area,
                   QColor(217, 119, 6), QStringLiteral("A"));
    if (pointB_)
        DrawMarker(painter, plot.Project(pointB_->TimeMs(), pointB_->primaryValue), plot.area,
                   QColor(5, 150, 105), QStringLiteral("B"));
}
} // namespace app::ui::trend
