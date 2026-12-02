#ifndef APP_UI_TREND_TRENDPLOTRENDERER_H
#define APP_UI_TREND_TRENDPLOTRENDERER_H

#include "app/ui/trend/trendplotseries.h"
#include "app/ui/trend/trendruler.h"

namespace app::ui::trend
{
struct TrendSecondaryAnchor
{
    QPointF point;
    double value = 0.0;
};

struct TrendPlotHitTargets
{
    QVector<QPair<QPointF, QString>> eventMarkers;
    QVector<QPair<QPointF, QString>> primaryMarkers;
    QVector<TrendSecondaryAnchor> secondaryMarkers;
    TrendSeries primarySeries;
    TrendSeries secondarySeries;
};

struct TrendPlotView
{
    QRect bounds;
    TrendPlotCoordinates coordinates;
    qint64 dataStartMs = 0;
    bool followLatest = true;
    bool showSecondary = false;
};

struct TrendPlotHover
{
    std::optional<QPointF> cursor;
    std::optional<TrendSecondaryAnchor> secondary;
};

QRectF TrendPlotArea(const QRect& bounds, bool showSecondary);
QRectF TrendSecondaryToggleArea(const QRect& bounds, const QRectF& plotArea);
TrendPlotHitTargets DrawTrendPlot(QPainter& painter, const TrendPlotView& view,
                                 const QVector<TrendSample>& samples, const QVector<TrendEventPoint>& events,
                                 const TrendDisplaySpec& display, const TrendRuler& ruler, const TrendPlotHover& hover);
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDPLOTRENDERER_H
