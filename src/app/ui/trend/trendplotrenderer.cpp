#include "app/ui/trend/trendplotrenderer.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>

#include "app/core/utf8text.h"

namespace app::ui::trend
{
namespace
{
QColor EventColor(const TrendEventPoint& eventPoint)
{
    switch(eventPoint.category)
    {
    case TrendEventCategory::GasThreshold:
        if(eventPoint.thresholdLevel == 2)
            return QColor(220, 40, 40);
        if(eventPoint.thresholdLevel == 1)
            return QColor(210, 130, 40);
        return QColor(180, 80, 80);
    case TrendEventCategory::TemperatureThreshold:
        return QColor(155, 95, 220);
    case TrendEventCategory::ValveState:
        return QColor(24, 140, 76);
    case TrendEventCategory::Sensor:
        return QColor(185, 60, 150);
    default:
        return QColor(180, 80, 80);
    }
}

bool IsGasThresholdRemovalEvent(const TrendEventPoint& eventPoint)
{
    if(eventPoint.category != TrendEventCategory::GasThreshold)
        return false;
    return eventPoint.text.contains(app::core::utf8::u8s(u8"снят"), Qt::CaseInsensitive);
}

bool IsOverloadEvent(const TrendEventPoint& eventPoint)
{
    if(eventPoint.category != TrendEventCategory::GasThreshold)
        return false;
    return eventPoint.text.contains(app::core::utf8::u8s(u8"перегруз"), Qt::CaseInsensitive);
}

bool ShouldSnapEventToThreshold(const TrendEventPoint& eventPoint)
{
    if(eventPoint.category != TrendEventCategory::GasThreshold)
        return false;
    if(IsGasThresholdRemovalEvent(eventPoint))
        return false;
    if(IsOverloadEvent(eventPoint))
        return false;
    return (eventPoint.thresholdLevel == 1 || eventPoint.thresholdLevel == 2);
}

QVector<double> BuildLinearTicks(double minValue, double maxValue, int targetTickCount)
{
    QVector<double> ticks;
    if (maxValue <= minValue || targetTickCount < 2)
        return ticks;

    const double roughStep = (maxValue - minValue) / static_cast<double>(targetTickCount - 1);
    const double step = NiceLinearStep(roughStep);
    const double epsilon = step * 1e-6;
    const double firstTick = std::ceil((minValue - epsilon) / step) * step;
    const double lastTick = std::floor((maxValue + epsilon) / step) * step;
    for (double tick = firstTick; tick <= lastTick + epsilon; tick += step)
        ticks.push_back(tick);
    return ticks;
}

int AxisDecimals(double step)
{
    if (step <= 0.0)
        return 3;

    int decimals = 0;
    double scaled = step;
    while (scaled < 1.0 && decimals < 4)
    {
        scaled *= 10.0;
        ++decimals;
    }
    return decimals;
}

QVector<qint64> BuildTimeTicks(qint64 minTime, qint64 maxTime, int targetTickCount)
{
    QVector<qint64> ticks;
    if (maxTime <= minTime || targetTickCount < 2)
        return ticks;

    static constexpr qint64 kTickStepsMs[] = {
        1000,
        2000,
        5000,
        10000,
        15000,
        30000,
        60000,
        120000,
        300000,
        600000,
        900000,
        1800000,
        3600000
    };

    const qint64 span = maxTime - minTime;
    const qint64 roughStep = std::max<qint64>(1000, span / std::max(1, targetTickCount - 1));
    qint64 chosenStep = kTickStepsMs[std::size(kTickStepsMs) - 1];
    for (const qint64 step : kTickStepsMs)
    {
        if (step >= roughStep)
        {
            chosenStep = step;
            break;
        }
    }

    const qint64 firstTick = ((minTime + chosenStep - 1) / chosenStep) * chosenStep;
    for (qint64 tick = firstTick; tick <= maxTime; tick += chosenStep)
        ticks.push_back(tick);
    return ticks;
}

QString FormatTimeTick(qint64 timeMs)
{
    const QDateTime ts = QDateTime::fromMSecsSinceEpoch(timeMs);
    return ts.time().toString("HH:mm:ss");
}

void DrawPrimaryAxes(QPainter& p, const TrendPlotCoordinates& coordinates, const QString& units)
{
    const QRectF& plot = coordinates.area;
    const double minY = coordinates.minY;
    const double maxY = coordinates.maxY;
    const QVector<double> yTicks = BuildLinearTicks(minY, maxY, 6);
    const double yTickStep = (yTicks.size() >= 2) ? (yTicks.at(1) - yTicks.at(0)) : (maxY - minY);
    const int yAxisDecimals = AxisDecimals(yTickStep);
    const QVector<qint64> timeTicks = BuildTimeTicks(coordinates.time.startMs, coordinates.time.endMs, 6);
    p.save();
    p.setClipRect(plot.adjusted(1, 1, -1, -1));
    p.setPen(QPen(QColor(232, 235, 239), 1));
    for (const double tick : yTicks)
    {
        const qreal y = coordinates.Project(coordinates.time.startMs, tick).y();
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }
    for (const qint64 tick : timeTicks)
    {
        const qreal x = coordinates.Project(tick, minY).x();
        p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    p.restore();

    p.setPen(QPen(QColor(80, 80, 80), 1));
    for (const double tick : yTicks)
    {
        const qreal y = coordinates.Project(coordinates.time.startMs, tick).y();
        p.drawLine(QPointF(plot.left() - 5, y), QPointF(plot.left(), y));
        p.drawText(QRectF(4, y - 10, plot.left() - 10, 20),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(tick, 'f', yAxisDecimals));
    }
    for (const qint64 tick : timeTicks)
    {
        const qreal x = coordinates.Project(tick, minY).x();
        p.drawLine(QPointF(x, plot.bottom()), QPointF(x, plot.bottom() + 5));
        p.drawText(QRectF(x - 36, plot.bottom() + 8, 72, 18),
                   Qt::AlignHCenter | Qt::AlignTop,
                   FormatTimeTick(tick));
    }
    p.drawText(QRectF(6, 2, 80, 16), Qt::AlignLeft, units);
}

std::pair<std::optional<double>, std::optional<double>> ExtractThresholds(const QVector<TrendEventPoint>& eventPoints)
{
    std::optional<double> threshold1;
    std::optional<double> threshold2;
    for(const auto& eventPoint : eventPoints)
    {
        if(!ShouldSnapEventToThreshold(eventPoint))
            continue;
        if(!threshold1.has_value() && eventPoint.thresholdLevel == 1)
            threshold1 = eventPoint.concentration;
        if(!threshold2.has_value() && eventPoint.thresholdLevel == 2)
            threshold2 = eventPoint.concentration;
        if(threshold1.has_value() && threshold2.has_value())
            break;
    }
    return {threshold1, threshold2};
}

void DrawThresholds(QPainter& p, const TrendPlotCoordinates& coordinates,
                    std::optional<double> threshold1, std::optional<double> threshold2)
{
    const auto& plot = coordinates.area;
    const auto timeRange = coordinates.time;
    auto drawThreshold = [&](double value, const QColor& color, const QString& name) {
        const QPointF left = coordinates.Project(timeRange.startMs, value);
        const QPointF right = coordinates.Project(timeRange.endMs, value);
        p.setPen(QPen(color, 1, Qt::DashLine));
        p.drawLine(left, right);
        p.drawText(QRectF(plot.left() + 4, left.y() - 12, 140, 12), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("%1: %2").arg(name).arg(value, 0, 'f', 3));
    };
    if(threshold1.has_value())
        drawThreshold(*threshold1, QColor(200, 120, 20), app::core::utf8::u8s(u8"Порог 1"));
    if(threshold2.has_value())
        drawThreshold(*threshold2, QColor(200, 40, 40), app::core::utf8::u8s(u8"Порог 2"));
}

QString FormatTimeInfo(const QDateTime& timestamp, qint64 dataStartMs)
{
    const double fromStartSec = static_cast<double>(timestamp.toMSecsSinceEpoch() - dataStartMs) / 1000.0;
    return app::core::utf8::u8s(u8"Время: %1\nОт старта: %2 с")
        .arg(timestamp.toString("dd.MM.yyyy HH:mm:ss"))
        .arg(fromStartSec, 0, 'f', 1);
}

QPainterPath MakeSeriesPath(const TrendSeries& series, const TrendPlotCoordinates& coordinates)
{
    QPainterPath path;
    bool hasFirst = false;
    for (const auto& point : series)
    {
        const QPointF projected = coordinates.Project(point.first, point.second);
        if (!hasFirst)
        {
            path.moveTo(projected);
            hasFirst = true;
        }
        else
        {
            path.lineTo(projected);
        }
    }
    return path;
}

void DrawSecondarySeries(QPainter& p, const TrendPlotCoordinates& coordinates, const TrendSecondaryScale& scale,
                         const TrendSeries& series, QVector<TrendSecondaryAnchor>& markers)
{
    const QRectF& plot = coordinates.area;
    const TrendPlotCoordinates secondary{plot, coordinates.time, scale.minimum, scale.maximum};
    const auto project = [&](const QPair<qint64, double>& point) {
        return secondary.Project(point.first, std::clamp(point.second, scale.minimum, scale.maximum));
    };

    QPainterPath path;
    bool hasFirst = false;
    for (const auto& point : series)
    {
        const QPointF projected = project(point);
        if (!hasFirst)
        {
            path.moveTo(projected);
            hasFirst = true;
        }
        else
        {
            path.lineTo(projected);
        }
        if (coordinates.time.Contains(point.first) && plot.contains(projected))
            markers.push_back({projected, point.second});
    }
    if (!path.isEmpty())
    {
        p.setPen(QPen(QColor(90, 90, 90, 210), 1, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
    }
    p.setPen(QPen(QColor(50, 50, 50), 1));
    p.drawLine(QPointF(plot.right(), plot.top()), QPointF(plot.right(), plot.bottom()));
}

void DrawPrimaryMarkers(QPainter& p, const TrendPlotCoordinates& coordinates,
                        const QVector<TrendSample>& samples, const TrendVisibleSamples& range,
                        const TrendChannelSpec& channel, qint64 dataStartMs,
                        QVector<QPair<QPointF, QString>>& markers)
{
    const auto& plot = coordinates.area;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(40, 120, 220, 190));
    for(int i = range.firstIdx; i >= 0 && i <= range.lastIdx; ++i)
    {
        const auto& sample = samples.at(i);
        const qint64 t = sample.time.toMSecsSinceEpoch();
        if (!coordinates.time.Contains(t))
            continue;
        const QPointF pt = coordinates.Project(t, sample.concentration);
        p.drawEllipse(pt, 2.0, 2.0);
        if(plot.contains(pt))
        {
            markers.push_back(
                {pt, QString("%1: %2 %3\n%4")
                         .arg(channel.label)
                         .arg(sample.concentration, 0, 'f', 3)
                         .arg(channel.units)
                         .arg(FormatTimeInfo(sample.time, dataStartMs))});
        }
    }
}

double SmoothedEventValue(const TrendSeries& plottedSeries, qint64 tMs, double fallbackY)
{
    if(plottedSeries.isEmpty())
        return fallbackY;
    const auto cmp = [](const QPair<qint64, double>& p, qint64 value) { return p.first < value; };
    auto it = std::lower_bound(plottedSeries.begin(), plottedSeries.end(), tMs, cmp);
    if(it == plottedSeries.begin())
        return it->second;
    if(it == plottedSeries.end())
        return plottedSeries.back().second;
    const auto& right = *it;
    const auto& left = *(it - 1);
    const qint64 dt = std::max<qint64>(1, right.first - left.first);
    const double alpha = static_cast<double>(tMs - left.first) / static_cast<double>(dt);
    return left.second + (right.second - left.second) * std::clamp(alpha, 0.0, 1.0);
}

qint64 NearestThresholdCrossingTime(const TrendSeries& plottedSeries, int averageWindow,
                                    qint64 eventMs, double thresholdValue)
{
    if(plottedSeries.size() < 2)
        return eventMs;

    const auto cmp = [](const QPair<qint64, double>& p, qint64 value) { return p.first < value; };
    auto it = std::lower_bound(plottedSeries.begin(), plottedSeries.end(), eventMs, cmp);
    int centerIndex = static_cast<int>(std::distance(plottedSeries.begin(), it));
    const int maxIndex = static_cast<int>(plottedSeries.size()) - 1;
    centerIndex = std::clamp(centerIndex, 1, maxIndex);

    const int searchRadius = std::max(8, averageWindow * 3);
    const int beginIndex = std::max(1, centerIndex - searchRadius);
    const int endIndex = std::min(static_cast<int>(plottedSeries.size()) - 1, centerIndex + searchRadius);

    qint64 bestTime = eventMs;
    qint64 bestDistance = std::numeric_limits<qint64>::max();
    for(int i = beginIndex; i <= endIndex; ++i)
    {
        const auto& left = plottedSeries.at(i - 1);
        const auto& right = plottedSeries.at(i);
        const double y0 = left.second - thresholdValue;
        const double y1 = right.second - thresholdValue;
        if(std::abs(y0) < 1e-12)
        {
            const qint64 distance = std::llabs(left.first - eventMs);
            if(distance < bestDistance)
            {
                bestDistance = distance;
                bestTime = left.first;
            }
            continue;
        }
        if(y0 * y1 > 0.0 || std::abs(y1 - y0) < 1e-12)
            continue;

        const double alpha = std::clamp((-y0) / (y1 - y0), 0.0, 1.0);
        const qint64 crossingTime = left.first + static_cast<qint64>(std::llround(alpha * static_cast<double>(right.first - left.first)));
        const qint64 distance = std::llabs(crossingTime - eventMs);
        if(distance < bestDistance)
        {
            bestDistance = distance;
            bestTime = crossingTime;
        }
    }
    return bestTime;
}

void DrawEventMarkers(QPainter& p, const TrendPlotCoordinates& coordinates,
                      const QVector<TrendEventPoint>& eventPoints, const TrendSeries& plottedSeries,
                      const TrendVisibleSamples& range, qint64 dataStartMs,
                      std::optional<double> threshold1, std::optional<double> threshold2,
                      QVector<QPair<QPointF, QString>>& markers)
{
    const auto& plot = coordinates.area;
    for(const auto& eventPoint : eventPoints)
    {
        qint64 t = eventPoint.time.toMSecsSinceEpoch();
        if (!coordinates.time.Contains(t))
            continue;
        double eventY = range.useMovingAverage ? SmoothedEventValue(plottedSeries, t, eventPoint.concentration) : eventPoint.concentration;
        const bool snapToThreshold = ShouldSnapEventToThreshold(eventPoint);
        if(snapToThreshold && eventPoint.thresholdLevel == 1)
        {
            if(threshold1.has_value())
            {
                eventY = *threshold1;
                if(range.useMovingAverage)
                    t = NearestThresholdCrossingTime(plottedSeries, range.averageWindow, t, *threshold1);
            }
        }
        else if(snapToThreshold && eventPoint.thresholdLevel == 2)
        {
            if(threshold2.has_value())
            {
                eventY = *threshold2;
                if(range.useMovingAverage)
                    t = NearestThresholdCrossingTime(plottedSeries, range.averageWindow, t, *threshold2);
            }
        }
        const QPointF pt = coordinates.Project(t, eventY);
        const QColor eventColor = EventColor(eventPoint);
        if(range.useMovingAverage)
        {
            const double snappedX = std::floor(pt.x()) + 0.5;
            p.setPen(QPen(eventColor, 1));
            p.drawLine(QPointF(snappedX, plot.top()), QPointF(snappedX, plot.bottom()));
            p.setPen(QPen(QColor(255, 255, 255), 1));
            const QPointF anchor(snappedX, plot.top() + 8.0);
            if(plot.contains(anchor))
            {
                markers.push_back(
                    {anchor, app::core::utf8::u8s(u8"Событие: %1\n%2")
                                 .arg(eventPoint.text)
                                 .arg(FormatTimeInfo(eventPoint.time, dataStartMs))});
            }
        }
        else if(plot.contains(pt))
        {
            p.setPen(QPen(eventColor.darker(140), 1));
            p.setBrush(eventColor);
            QPolygonF diamond;
            diamond << QPointF(pt.x(), pt.y() - 5.0)
                    << QPointF(pt.x() + 5.0, pt.y())
                    << QPointF(pt.x(), pt.y() + 5.0)
                    << QPointF(pt.x() - 5.0, pt.y());
            p.drawPolygon(diamond);
            markers.push_back(
                {pt, app::core::utf8::u8s(u8"Событие: %1\n%2")
                         .arg(eventPoint.text)
                         .arg(FormatTimeInfo(eventPoint.time, dataStartMs))});
        }
    }
}

void DrawPrimaryCrosshair(QPainter& p, const TrendPlotCoordinates& coordinates,
                          const std::optional<TrendRulerPoint>& point)
{
    const auto& plot = coordinates.area;
    if (point)
    {
        const QPointF cursorPoint = coordinates.Project(point->TimeMs(), point->primaryValue);
        const QColor crosshairColor(13, 148, 136, 180);
        p.setPen(QPen(crosshairColor, 1, Qt::DashLine));
        p.drawLine(QPointF(cursorPoint.x(), plot.top()), QPointF(cursorPoint.x(), plot.bottom()));
        p.drawLine(QPointF(plot.left(), cursorPoint.y()), QPointF(plot.right(), cursorPoint.y()));
        p.setPen(QPen(crosshairColor.darker(140), 1));
        p.setBrush(QColor(255, 255, 255, 230));
        p.drawEllipse(cursorPoint, 3.5, 3.5);
    }
}

void DrawPrimaryCrosshairLabels(QPainter& p, const TrendPlotCoordinates& coordinates,
                                const std::optional<TrendRulerPoint>& point)
{
    const auto& plot = coordinates.area;
    if (point)
    {
        const QPointF cursorPoint = coordinates.Project(point->TimeMs(), point->primaryValue);
        const QRectF leftLabelRect(4.0, cursorPoint.y() - 10.0, plot.left() - 10.0, 20.0);
        p.fillRect(leftLabelRect.adjusted(0.0, 0.0, -4.0, 0.0), QColor(240, 253, 250, 240));
        p.setPen(QPen(QColor(15, 118, 110), 1));
        p.drawText(leftLabelRect.adjusted(0.0, 0.0, -6.0, 0.0),
                   Qt::AlignRight | Qt::AlignVCenter,
                    QString::number(point->primaryValue, 'f', 3));

        const QRectF bottomLabelRect(cursorPoint.x() - 42.0, plot.bottom() + 26.0, 84.0, 18.0);
        p.fillRect(bottomLabelRect, QColor(240, 253, 250, 240));
        p.drawText(bottomLabelRect,
                   Qt::AlignHCenter | Qt::AlignVCenter,
                   point->time.time().toString("HH:mm:ss"));
    }
}

void DrawSecondaryAxis(QPainter& p, const TrendPlotView& view, const TrendSecondaryScale& scale,
                       const TrendChannelSpec& channel, const std::optional<TrendRulerPoint>& point,
                       const std::optional<TrendSecondaryAnchor>& secondaryHover)
{
    const auto& plot = view.coordinates.area;
    const qreal axisX = plot.right() + 10.0;
    const qreal textLeft = axisX + 8.0;
    const qreal textWidth = std::max<qreal>(42.0, view.bounds.right() - textLeft - 4.0);
    const double axisRange = std::max(1e-9, scale.maximum - scale.minimum);
    auto yForAxisSecondary = [&](double u) -> qreal {
        const double alpha = (u - scale.minimum) / axisRange;
        return plot.bottom() - std::clamp(alpha, 0.0, 1.0) * (plot.bottom() - plot.top());
    };

    p.setPen(QPen(QColor(50, 50, 50), 1));
    p.drawLine(QPointF(axisX, plot.top()), QPointF(axisX, plot.bottom()));

    const double tickStart = std::ceil(scale.minimum / scale.tickStep) * scale.tickStep;
    const double tickEnd = std::floor(scale.maximum / scale.tickStep) * scale.tickStep;
    p.setPen(QPen(QColor(45, 45, 45), 1));
    for (double tick = tickStart; tick <= tickEnd + 1e-9; tick += scale.tickStep)
    {
        const qreal y = yForAxisSecondary(tick);
        const bool majorTick = std::fmod(std::round(tick / scale.tickStep), 2.0) == 0.0;
        p.drawLine(QPointF(axisX - (majorTick ? 5.0 : 3.0), y), QPointF(axisX, y));
        if (majorTick)
        {
            p.drawText(QRectF(textLeft, y - 10, textWidth, 20),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       QString::number(tick, 'f', 2));
        }
    }
    const QRectF axisTitleRect(textLeft, plot.top() - 18.0, 70.0, 16.0);
    p.fillRect(axisTitleRect.adjusted(-2.0, 0.0, 2.0, 0.0), QColor(248, 250, 252, 235));
    p.setPen(QPen(QColor(71, 85, 105), 1));
    p.drawText(axisTitleRect, Qt::AlignLeft | Qt::AlignVCenter,
               QString("%1, %2").arg(channel.label, channel.units));

    if (point)
    {
        const double hoveredSecondary = std::clamp(point->secondaryValue, scale.minimum, scale.maximum);
        const qreal y = yForAxisSecondary(hoveredSecondary);
        const QColor crosshairColor(13, 148, 136, 180);

        const double secondaryX = plot.left() +
            (static_cast<double>(point->TimeMs() - view.coordinates.time.startMs) /
             static_cast<double>(view.coordinates.time.Span())) *
                plot.width();
        const QPointF secondaryPoint(secondaryX, y);
        if (plot.contains(secondaryPoint))
        {
            p.setPen(QPen(crosshairColor.darker(140), 1));
            p.setBrush(QColor(255, 255, 255, 230));
            p.drawEllipse(secondaryPoint, 3.5, 3.5);
        }

        p.setPen(QPen(QColor(15, 118, 110), 1));
        p.drawLine(QPointF(axisX - 7, y), QPointF(axisX + 2, y));
        const qreal labelTop = std::clamp(y - 10.0, plot.top(), plot.bottom() - 20.0);
        const QRectF labelRect(textLeft, labelTop, textWidth, 20.0);
        p.fillRect(labelRect.adjusted(-2.0, 0.0, 0.0, 0.0), QColor(240, 253, 250, 240));
        p.drawText(labelRect,
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(hoveredSecondary, 'f', 3));
    }
    else if (secondaryHover)
    {
        const qreal y = std::clamp(secondaryHover->point.y(), plot.top(), plot.bottom());
        const QColor crosshairColor(13, 148, 136, 180);
        p.setPen(QPen(crosshairColor.darker(140), 1));
        p.setBrush(QColor(255, 255, 255, 230));
        p.drawEllipse(secondaryHover->point, 3.5, 3.5);
        p.setPen(QPen(QColor(15, 118, 110), 1));
        p.drawLine(QPointF(axisX - 7, y), QPointF(axisX + 2, y));
        const qreal labelTop = std::clamp(y - 10.0, plot.top(), plot.bottom() - 20.0);
        const QRectF labelRect(textLeft, labelTop, textWidth, 20.0);
        p.fillRect(labelRect.adjusted(-2.0, 0.0, 0.0, 0.0), QColor(240, 253, 250, 240));
        p.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(secondaryHover->value, 'f', 3));
    }
}

void DrawMode(QPainter& p, const TrendPlotView& view)
{
    const auto& plot = view.coordinates.area;
    const double leftSec = static_cast<double>(view.coordinates.time.startMs - view.dataStartMs) / 1000.0;
    const double rightSec = static_cast<double>(view.coordinates.time.endMs - view.dataStartMs) / 1000.0;
    const QString modeText = view.followLatest ? app::core::utf8::u8s(u8"РЕАЛЬНОЕ ВРЕМЯ") : app::core::utf8::u8s(u8"ИСТОРИЯ");
    p.drawText(QRectF(plot.left(), 2, plot.width() - 240, 16), Qt::AlignLeft,
               QString("%1  [%2 с .. %3 с]").arg(modeText)
                    .arg(leftSec, 0, 'f', 1)
                    .arg(rightSec, 0, 'f', 1));
}
} // namespace

QRectF TrendPlotArea(const QRect& bounds, bool showSecondary)
{
    const int rightMargin = showSecondary ? 82 : 20;
    return bounds.adjusted(64, 20, -rightMargin, -56);
}

QRectF TrendSecondaryToggleArea(const QRect& bounds, const QRectF& plotArea)
{
    if (plotArea.isEmpty())
        return {};

    const qreal rightSpace = std::max<qreal>(16.0, bounds.right() - plotArea.right());
    return QRectF(plotArea.right(), plotArea.top(), rightSpace, plotArea.height());
}

TrendPlotHitTargets DrawTrendPlot(QPainter& p, const TrendPlotView& view,
                                 const QVector<TrendSample>& samples, const QVector<TrendEventPoint>& events,
                                 const TrendDisplaySpec& display, const TrendRuler& ruler, const TrendPlotHover& hover)
{
    TrendPlotHitTargets hitTargets;
    const auto& coordinates = view.coordinates;
    const auto& plot = coordinates.area;
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.fillRect(view.bounds, QColor(Qt::white));
    p.setPen(QPen(QColor(220, 220, 220), 1));
    p.drawRect(plot);

    if (samples.isEmpty())
    {
        p.setPen(QPen(QColor(Qt::darkGray)));
        p.drawText(plot, Qt::AlignCenter, app::core::utf8::u8s(u8"Нет данных для тренда"));
        return hitTargets;
    }

    DrawPrimaryAxes(p, coordinates, display.primary.units);
    const auto range = ComputeVisibleSampleRange(samples, coordinates.time, plot.width());
    const auto primarySeries = BuildPlottedSeries(samples, range, &TrendSample::concentration);
    hitTargets.primarySeries = DecimateSeriesForPath(primarySeries, coordinates.time, plot.width());
    const auto [threshold1, threshold2] = ExtractThresholds(events);

    p.save();
    p.setClipRect(plot.adjusted(1, 1, -1, -1));
    DrawThresholds(p, coordinates, threshold1, threshold2);
    p.setPen(QPen(QColor(40, 120, 220), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(MakeSeriesPath(hitTargets.primarySeries, coordinates));

    TrendSecondaryScale secondaryScale;
    if (view.showSecondary)
    {
        secondaryScale = ComputeSecondaryScale(samples, range, coordinates.time, display.secondary.axis);
        const auto secondarySeries = BuildPlottedSeries(samples, range, &TrendSample::voltage);
        hitTargets.secondarySeries = DecimateSeriesForPath(secondarySeries, coordinates.time, plot.width());
        DrawSecondarySeries(p, coordinates, secondaryScale, hitTargets.secondarySeries, hitTargets.secondaryMarkers);
    }

    const auto hoveredPoint = hover.cursor && plot.contains(*hover.cursor)
        ? TrendRuler::PickPoint(samples, hitTargets.primarySeries, hitTargets.secondarySeries,
                                plot, coordinates.time, *hover.cursor)
        : std::nullopt;
    if (range.showPrimaryMarkers)
        DrawPrimaryMarkers(p, coordinates, samples, range, display.primary, view.dataStartMs, hitTargets.primaryMarkers);
    DrawEventMarkers(p, coordinates, events, primarySeries, range, view.dataStartMs, threshold1, threshold2,
                     hitTargets.eventMarkers);
    ruler.Draw(p, coordinates);
    DrawPrimaryCrosshair(p, coordinates, hoveredPoint);
    p.restore();

    DrawPrimaryCrosshairLabels(p, coordinates, hoveredPoint);
    if (view.showSecondary)
        DrawSecondaryAxis(p, view, secondaryScale, display.secondary, hoveredPoint, hover.secondary);
    else
    {
        const QRectF toggleRect = TrendSecondaryToggleArea(view.bounds, plot);
        p.setPen(QPen(QColor(175, 180, 188), 1));
        p.drawText(toggleRect.adjusted(0, 0, -2, 0), Qt::AlignCenter, display.secondary.label);
    }
    DrawMode(p, view);
    return hitTargets;
}
} // namespace app::ui::trend
