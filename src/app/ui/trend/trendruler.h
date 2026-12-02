#ifndef APP_UI_TREND_TRENDRULER_H
#define APP_UI_TREND_TRENDRULER_H

#include <QPair>
#include <QRectF>

#include <optional>

#include "app/ui/trend/trendviewport.h"

class QPainter;

namespace app::ui::trend
{
struct TrendPlotCoordinates
{
    QRectF area;
    TrendTimeRange time;
    double minY = 0.0;
    double maxY = 0.0;

    QPointF Project(qint64 timeMs, double yValue) const;
};

struct TrendRulerPoint
{
    QDateTime time;
    double primaryValue = 0.0;
    double secondaryValue = 0.0;

    qint64 TimeMs() const { return time.toMSecsSinceEpoch(); }
};

class TrendRuler
{
public:
    enum class Handle { A, B };

    static std::optional<TrendRulerPoint> PickPoint(const QVector<TrendSample>& samples,
                                                   const QVector<QPair<qint64, double>>& primarySeries,
                                                   const QVector<QPair<qint64, double>>& secondarySeries,
                                                   const QRectF& area, TrendTimeRange time,
                                                   const QPointF& cursor);

    std::optional<Handle> HitTest(const QPointF& cursor, const TrendPlotCoordinates& plot) const;
    void Place(Handle handle, const TrendRulerPoint& point);
    void PlaceNearest(const TrendRulerPoint& point);
    bool HasPoints() const;
    void Clear();
    QString Readout(const TrendDisplaySpec& display, bool showSecondary) const;
    void Draw(QPainter& painter, const TrendPlotCoordinates& plot) const;

private:
    std::optional<TrendRulerPoint> pointA_;
    std::optional<TrendRulerPoint> pointB_;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDRULER_H
