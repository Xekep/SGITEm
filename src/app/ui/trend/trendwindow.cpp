#include "app/ui/trend/trendwindow.h"

#include <QColor>
#include <QCoreApplication>
#include <QContextMenuEvent>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWhatsThis>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>

#include "protocol/model/sgitempayload.h"
#include "app/ui/services/trendcsvexporter.h"

namespace app::ui::trend
{

namespace {

QString trTrend(const char* sourceText)
{
    return QCoreApplication::translate("TrendWindow", sourceText);
}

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
    return eventPoint.text.contains(trTrend("снят"), Qt::CaseInsensitive);
}

bool IsOverloadEvent(const TrendEventPoint& eventPoint)
{
    if(eventPoint.category != TrendEventCategory::GasThreshold)
        return false;
    return eventPoint.text.contains(trTrend("перегруз"), Qt::CaseInsensitive);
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

QString BuildMetricsQuickHelpHtml(const QString& concentrationUnits)
{
    return trTrend(
        "<div style='max-width:460px;'>"
        "<b>Метрики окна тренда</b><br/>"
        "Все метрики считаются только по видимой части графика.<br/>"
        "<br/>"
        "<table cellspacing='0' cellpadding='3' border='0'>"
        "<tr><td><b>Cmin / Cmax / Cavg</b></td>"
        "<td><code>min(C), max(C), (1/N)&Sigma;C</code></td>"
        "<td>Минимум, максимум и среднее.</td></tr>"
        "<tr><td><b>rC</b></td>"
        "<td><code>Cmax - Cmin</code></td>"
        "<td>Размах концентрации.</td></tr>"
        "<tr><td><b>&Delta;C</b></td>"
        "<td><code>Clast - Cfirst</code></td>"
        "<td>Смещение от начала окна к концу.</td></tr>"
        "<tr><td><b>&Delta;C/&Delta;t</b></td>"
        "<td><code>(Clast - Cfirst) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения.</td></tr>"
        "<tr><td><b>sC</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(Ci - Cavg)<sup>2</sup>)</code></td>"
        "<td>Разброс и шум сигнала.</td></tr>"
        "<tr><td><b>Umin / Umax / Uavg</b></td>"
        "<td><code>min(U), max(U), (1/N)&Sigma;U</code></td>"
        "<td>Минимум, максимум и среднее по U.</td></tr>"
        "<tr><td><b>rU</b></td>"
        "<td><code>Umax - Umin</code></td>"
        "<td>Размах напряжения.</td></tr>"
        "<tr><td><b>&Delta;U</b></td>"
        "<td><code>Ulast - Ufirst</code></td>"
        "<td>Смещение напряжения.</td></tr>"
        "<tr><td><b>&Delta;U/&Delta;t</b></td>"
        "<td><code>(Ulast - Ufirst) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения U.</td></tr>"
        "<tr><td><b>sU</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(Ui - Uavg)<sup>2</sup>)</code></td>"
        "<td>Разброс напряжения.</td></tr>"
        "</table>"
        "<br/>"
        "Единицы концентрации: <b>%1</b>."
        "</div>")
        .arg(concentrationUnits.toHtmlEscaped());
}

QString BuildRulerQuickHelpHtml(const QString& concentrationUnits)
{
    return trTrend(
        "<div style='max-width:420px;'>"
        "<b>A/B-линейка</b><br/>"
        "Щёлкните по графику два раза, чтобы поставить точки <b>A</b> и <b>B</b>.<br/>"
        "Потом их можно перетаскивать мышью.<br/>"
        "<br/>"
        "<table cellspacing='0' cellpadding='3' border='0'>"
        "<tr><td><b>&Delta;t</b></td>"
        "<td><code>tB - tA</code></td>"
        "<td>Время между точками.</td></tr>"
        "<tr><td><b>&Delta;C</b></td>"
        "<td><code>CB - CA</code></td>"
        "<td>Изменение концентрации (%1).</td></tr>"
        "<tr><td><b>&Delta;U</b></td>"
        "<td><code>UB - UA</code></td>"
        "<td>Изменение напряжения, если U отображается.</td></tr>"
        "</table>"
        "<br/>"
        "Правая кнопка мыши по графику - точная установка или сброс A/B."
        "</div>")
        .arg(concentrationUnits.toHtmlEscaped());
}

QString BuildNavigationQuickHelpHtml()
{
    return trTrend(
        "<div style='max-width:340px;'>"
        "<b>Навигация</b><br/>"
        "Левая кнопка - двигать график.<br/>"
        "Колесо мыши - масштаб по времени.<br/>"
        "<br/>"
        "<b>Ctrl</b> или <b>Shift</b> с колесом меняют шаг масштаба.<br/>"
        "Средняя кнопка возвращает график в режим реального времени.<br/>"
        "Двойной щелчок по правой зоне <b>U</b> показывает или скрывает напряжение."
        "</div>");
}

QString MetricBadgeStyle(bool highlighted)
{
    if(highlighted)
        return "display:inline-block; min-width:112px; padding:3px 8px; border-radius:5px; "
               "background:#ffe7a3; color:#7a4b00; border:1px solid #e1b12c; font-weight:600;";
    return "display:inline-block; min-width:112px; padding:3px 8px; border-radius:5px; "
           "background:#f7f7f7; color:#202020; border:1px solid #e5e7eb;";
}

QString MetricCellHtml(const QString& title, const QString& valueHtml)
{
    return QString(
        "<td width='132' style='padding:2px 6px 4px 6px; vertical-align:top;'>"
        "<div style='font-size:11px; color:#6b7280; margin-bottom:2px;'>%1</div>"
        "%2"
        "</td>")
        .arg(title.toHtmlEscaped(), valueHtml);
}

QString MetricRowHeaderHtml(const QString& label, const QString& units)
{
    return QString(
        "<td width='74' style='padding:2px 6px 4px 0; vertical-align:top;'>"
        "<div style='font-weight:700; color:#1f2937;'>%1</div>"
        "<div style='font-size:11px; color:#6b7280;'>%2</div>"
        "</td>")
        .arg(label.toHtmlEscaped(), units.toHtmlEscaped());
}

struct MetricRowTitles
{
    QString min;
    QString max;
    QString avg;
    QString range;
    QString drift;
    QString driftRate;
    QString stddev;
};

MetricRowTitles BuildMetricRowTitles(const QString& label)
{
    if (label == "U")
    {
        return MetricRowTitles{
            "Umin",
            "Umax",
            "Uavg",
            "rU",
            "ΔU",
            "ΔU/Δt",
            "sU"
        };
    }

    return MetricRowTitles{
        "Cmin",
        "Cmax",
        "Cavg",
        "rC",
        "ΔC",
        "ΔC/Δt",
        "sC"
    };
}

QString MetricRowHtml(const QString& label,
                      const QString& units,
                      const QString& minValueHtml,
                      const QString& maxValueHtml,
                      const QString& avgValueHtml,
                      const QString& rangeValueHtml,
                      const QString& deltaValueHtml,
                      const QString& rateValueHtml,
                      const QString& stdValueHtml)
{
    const MetricRowTitles titles = BuildMetricRowTitles(label);
    return QString(
        "<tr>"
        "%1%2%3%4%5%6%7%8"
        "</tr>")
        .arg(MetricRowHeaderHtml(label, units))
        .arg(MetricCellHtml(titles.min, minValueHtml))
        .arg(MetricCellHtml(titles.max, maxValueHtml))
        .arg(MetricCellHtml(titles.avg, avgValueHtml))
        .arg(MetricCellHtml(titles.range, rangeValueHtml))
        .arg(MetricCellHtml(titles.drift, deltaValueHtml))
        .arg(MetricCellHtml(titles.driftRate, rateValueHtml))
        .arg(MetricCellHtml(titles.stddev, stdValueHtml));
}

QString EmptyMetricBadgeHtml()
{
    return QString("<span style='%1'>-</span>").arg(MetricBadgeStyle(false));
}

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

QString FormatTimeTick(qint64 timeMs, qint64 spanMs)
{
    const QDateTime ts = QDateTime::fromMSecsSinceEpoch(timeMs);
    if (spanMs < 60 * 1000)
        return ts.time().toString("HH:mm:ss");
    return ts.time().toString("HH:mm:ss");
}

QString FormatDurationMs(qint64 durationMs)
{
    const qint64 absMs = std::llabs(durationMs);
    const qint64 totalSeconds = absMs / 1000;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;
    const qint64 tenths = (absMs % 1000) / 100;

    if (minutes > 0)
        return QString("%1:%2.%3")
            .arg(minutes)
            .arg(seconds, 2, 10, QLatin1Char('0'))
            .arg(tenths);

    return QString("%1.%2 с").arg(seconds).arg(tenths);
}

QString BuildRulerHintHtml()
{
    return trTrend(
        "<span style='color:#4b5563;'>"
        "A/B-линейка: щёлкните по двум точкам графика, затем тяните A или B."
        "</span>");
}

QString BuildRulerHtml(const QDateTime& timeA,
                       double concentrationA,
                       double voltageA,
                       const QDateTime& timeB,
                       double concentrationB,
                       double voltageB,
                       const QString& units,
                       bool showVoltage)
{
    const qint64 deltaMs = timeA.msecsTo(timeB);
    const double deltaC = concentrationB - concentrationA;
    const double deltaU = voltageB - voltageA;

    QString html = trTrend(
        "<span style='color:#374151;'><b>A/B</b>: "
        "&Delta;t = <b>%1</b> &nbsp;&nbsp; "
        "&Delta;C = <b>%2 %3</b>")
        .arg(FormatDurationMs(deltaMs).toHtmlEscaped())
        .arg(deltaC, 0, 'f', 3)
        .arg(units.toHtmlEscaped());

    if (showVoltage)
        html += trTrend(" &nbsp;&nbsp; &Delta;U = <b>%1 В</b>").arg(deltaU, 0, 'f', 3);

    html += "</span>";
    return html;
}

} // namespace

class TrendPlotWidget : public QOpenGLWidget
{
public:
    explicit TrendPlotWidget(QWidget* parent = nullptr)
        : QOpenGLWidget(parent)
    {
        setMouseTracking(true);
        setMinimumSize(640, 320);
        setAutoFillBackground(false);
        setUpdateBehavior(QOpenGLWidget::PartialUpdate);
    }

    void SetData(const QVector<TrendSample>& newSamples, const QVector<TrendEventPoint>& newEventPoints, const QString& units)
    {
        samplesPtr = &newSamples;
        eventPointsPtr = &newEventPoints;
        yUnits = units;
        if (newSamples.isEmpty())
        {
            SetHoveredPlotCursorPos(std::nullopt);
            SetHoveredVoltagePoint(std::nullopt);
            hoveredVoltageY.reset();
            hoveredVoltageValue.reset();
        }
        UpdateRulerReadout();
        update();
    }

    void SetStatsCallback(std::function<void(const QString&)> callback)
    {
        statsCallback = std::move(callback);
    }

    void SetRulerCallback(std::function<void(const QString&)> callback)
    {
        rulerCallback = std::move(callback);
        UpdateRulerReadout();
    }

    void SetShowVoltage(bool enabled)
    {
        showVoltage = enabled;
        update();
    }

    void SetExportCsvCallback(std::function<void()> callback)
    {
        exportCsvCallback = std::move(callback);
    }

    void SetVoltageVisibilityChangedCallback(std::function<void(bool)> callback)
    {
        voltageVisibilityChangedCallback = std::move(callback);
    }

private:
    struct DataRefs
    {
        const QVector<TrendSample>& samples;
        const QVector<TrendEventPoint>& eventPoints;
    };

    struct VoltageHoverAnchor
    {
        QPointF point;
        double voltage = 0.0;
    };

    struct RulerPoint
    {
        int sampleIndex = -1;
        qint64 timeMs = 0;
        QDateTime time;
        double concentration = 0.0;
        double voltage = 0.0;

        bool IsValid() const { return sampleIndex >= 0; }
    };

    enum class RulerHandle
    {
        None = 0,
        A,
        B
    };

    struct VisibleSampleRange
    {
        int firstIdx = -1;
        int lastIdx = -1;
        int visibleCount = 0;
        qint64 visibleSpanMs = 1;
        bool useMovingAverage = false;
        bool showConcentrationMarkers = false;
        int averageWindow = 3;
    };

    QRectF VoltageToggleRect() const
    {
        if(plotArea.isEmpty())
            return {};

        const qreal rightSpace = std::max<qreal>(16.0, rect().right() - plotArea.right());
        return QRectF(plotArea.right(), plotArea.top(), rightSpace, plotArea.height());
    }

    QString VoltageToggleTooltip() const
    {
        return showVoltage
            ? trTrend("Двойной щелчок: скрыть напряжение")
            : trTrend("Двойной щелчок: показать напряжение");
    }

protected:
    void paintGL() override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.fillRect(rect(), QColor(Qt::white));

        const int rightMargin = showVoltage ? 82 : 20;
        const QRectF plot = rect().adjusted(64, 20, -rightMargin, -56);
        plotArea = plot;
        p.setPen(QPen(QColor(220, 220, 220), 1));
        p.drawRect(plot);
        markerTooltipAnchors.clear();
        sampleTooltipAnchors.clear();
        voltageTooltipAnchors.clear();

        const DataRefs data = ResolveDataRefs();
        const QVector<TrendSample>& samples = data.samples;
        const QVector<TrendEventPoint>& eventPoints = data.eventPoints;

        if(samples.isEmpty())
        {
            renderedConcentrationSeries.clear();
            renderedVoltageSeries.clear();
            hoveredVoltagePoint.reset();
            hoveredVoltageY.reset();
            hoveredVoltageValue.reset();
            p.setPen(QPen(QColor(Qt::darkGray)));
            p.drawText(plot, Qt::AlignCenter, trTrend("Нет данных для тренда"));
            return;
        }

        UpdateTimeBounds(samples);
        const QPair<double, double> yRange = ComputeDisplayedYRange(samples);
        const double minY = yRange.first;
        const double maxY = yRange.second;
        const QVector<double> yTicks = BuildLinearTicks(minY, maxY, 6);
        const double yTickStep = (yTicks.size() >= 2) ? (yTicks.at(1) - yTicks.at(0)) : (maxY - minY);
        const int yAxisDecimals = AxisDecimals(yTickStep);
        const QVector<qint64> timeTicks = BuildTimeTicks(viewMinTime, viewMaxTime, 6);

        auto toPoint = [&](qint64 tMs, double yValue) -> QPointF {
            const double x = plot.left() + (static_cast<double>(tMs - viewMinTime) / static_cast<double>(viewMaxTime - viewMinTime)) * plot.width();
            const double y = plot.bottom() - ((yValue - minY) / (maxY - minY)) * plot.height();
            return {x, y};
        };
        auto formatTimeInfo = [&](const QDateTime& ts) -> QString {
            const double fromStartSec = static_cast<double>(ts.toMSecsSinceEpoch() - dataMinTime) / 1000.0;
            return trTrend("Время: %1\nОт старта: %2 с")
                .arg(ts.toString("dd.MM.yyyy HH:mm:ss"))
                .arg(fromStartSec, 0, 'f', 1);
        };

        p.save();
        p.setClipRect(plot.adjusted(1, 1, -1, -1));
        p.setPen(QPen(QColor(232, 235, 239), 1));
        for (const double tick : yTicks)
        {
            const qreal y = toPoint(viewMinTime, tick).y();
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        }
        for (const qint64 tick : timeTicks)
        {
            const qreal x = toPoint(tick, minY).x();
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        }
        p.restore();

        p.setPen(QPen(QColor(80, 80, 80), 1));
        for (const double tick : yTicks)
        {
            const qreal y = toPoint(viewMinTime, tick).y();
            p.drawLine(QPointF(plot.left() - 5, y), QPointF(plot.left(), y));
            p.drawText(QRectF(4, y - 10, plot.left() - 10, 20),
                       Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(tick, 'f', yAxisDecimals));
        }
        for (const qint64 tick : timeTicks)
        {
            const qreal x = toPoint(tick, minY).x();
            p.drawLine(QPointF(x, plot.bottom()), QPointF(x, plot.bottom() + 5));
            p.drawText(QRectF(x - 36, plot.bottom() + 8, 72, 18),
                       Qt::AlignHCenter | Qt::AlignTop,
                       FormatTimeTick(tick, viewMaxTime - viewMinTime));
        }
        p.drawText(QRectF(6, 2, 60, 16), Qt::AlignLeft, yUnits);

        const VisibleSampleRange visibleRange = ComputeVisibleSampleRange(samples, plot);
        const bool useMovingAverage = visibleRange.useMovingAverage;
        const bool showConcentrationMarkers = visibleRange.showConcentrationMarkers;
        const int averageWindow = visibleRange.averageWindow;
        const int firstIdx = visibleRange.firstIdx;
        const int lastIdx = visibleRange.lastIdx;
        const QVector<QPair<qint64, double>> plottedSeries =
            BuildPlottedSeries(samples, visibleRange, [](const TrendSample& sample) {
                return sample.concentration;
            });
        const QVector<QPair<qint64, double>> pathSeries =
            DecimateSeriesForPath(plottedSeries, plot, visibleRange.visibleSpanMs);
        renderedConcentrationSeries = pathSeries;
        QPainterPath path;
        bool hasFirst = false;
        for(const auto& point : pathSeries)
        {
            const QPointF pt = toPoint(point.first, point.second);
            if(!hasFirst)
            {
                path.moveTo(pt);
                hasFirst = true;
            }
            else
            {
                path.lineTo(pt);
            }
        }
        const auto [threshold1, threshold2] = ExtractThresholds(eventPoints);
        bool voltageAxisVisible = false;
        double voltageAxisMin = 0.0;
        double voltageAxisMax = 0.0;
        qreal voltageAxisYTop = plot.top();
        qreal voltageAxisYBottom = plot.bottom();
        p.save();
        p.setClipRect(plot.adjusted(1, 1, -1, -1));
        auto drawThreshold = [&](double value, const QColor& color, const QString& name) {
            const QPointF left = toPoint(viewMinTime, value);
            const QPointF right = toPoint(viewMaxTime, value);
            p.setPen(QPen(color, 1, Qt::DashLine));
            p.drawLine(left, right);
            p.drawText(QRectF(plot.left() + 4, left.y() - 12, 140, 12), Qt::AlignLeft | Qt::AlignVCenter,
                       QString("%1: %2").arg(name).arg(value, 0, 'f', 3));
        };
        if(threshold1.has_value())
            drawThreshold(*threshold1, QColor(200, 120, 20), trTrend("Порог 1"));
        if(threshold2.has_value())
            drawThreshold(*threshold2, QColor(200, 40, 40), trTrend("Порог 2"));
        p.setPen(QPen(QColor(40, 120, 220), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);

        if(showVoltage)
        {
            double minUVisible = std::numeric_limits<double>::max();
            double maxUVisible = std::numeric_limits<double>::lowest();
            bool haveVoltage = false;
            for(int i = firstIdx; i >= 0 && i <= lastIdx; ++i)
            {
                const auto& sample = samples.at(i);
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if(t < viewMinTime || t > viewMaxTime)
                    continue;
                const double u = std::clamp(sample.voltage, 0.0, 5.0);
                if(!haveVoltage)
                {
                    minUVisible = maxUVisible = u;
                    haveVoltage = true;
                }
                else
                {
                    minUVisible = std::min(minUVisible, u);
                    maxUVisible = std::max(maxUVisible, u);
                }
            }

            double minU = 0.0;
            double maxU = 5.0;
            if(haveVoltage)
            {
                // Use a local voltage window so oscillations stay readable,
                // but keep a minimum span to avoid over-amplifying tiny noise
                // into a fake "same shape as concentration" graph.
                static constexpr double kVoltageAxisStep = 0.25;
                static constexpr double kVoltageMinSpan = 1.0;
                const double visibleSpan = std::max(0.01, maxUVisible - minUVisible);
                const double paddedSpan = std::max(kVoltageMinSpan, visibleSpan * 1.8);
                const double center = (minUVisible + maxUVisible) * 0.5;

                minU = center - paddedSpan * 0.5;
                maxU = center + paddedSpan * 0.5;

                if(minU < 0.0)
                {
                    maxU -= minU;
                    minU = 0.0;
                }
                if(maxU > 5.0)
                {
                    minU -= (maxU - 5.0);
                    maxU = 5.0;
                }

                minU = std::clamp(minU, 0.0, 5.0);
                maxU = std::clamp(maxU, 0.0, 5.0);

                minU = std::floor(minU / kVoltageAxisStep) * kVoltageAxisStep;
                maxU = std::ceil(maxU / kVoltageAxisStep) * kVoltageAxisStep;

                minU = std::clamp(minU, 0.0, 5.0);
                maxU = std::clamp(maxU, 0.0, 5.0);

                if((maxU - minU) < kVoltageMinSpan)
                {
                    const double axisCenter = (maxU + minU) * 0.5;
                    minU = std::clamp(axisCenter - kVoltageMinSpan * 0.5, 0.0, 5.0 - kVoltageMinSpan);
                    maxU = minU + kVoltageMinSpan;
                }
            }

            auto toVoltagePoint = [&](qint64 tMs, double uValue) -> QPointF {
                const double x = plot.left() + (static_cast<double>(tMs - viewMinTime) / static_cast<double>(viewMaxTime - viewMinTime)) * plot.width();
                const double clampedU = std::clamp(uValue, minU, maxU);
                const double y = plot.bottom() - ((clampedU - minU) / (maxU - minU)) * plot.height();
                return {x, y};
            };

            const QVector<QPair<qint64, double>> plottedVoltageSeries =
                BuildPlottedSeries(samples, visibleRange, [](const TrendSample& sample) {
                    return sample.voltage;
                });
            const QVector<QPair<qint64, double>> voltagePathSeries =
                DecimateSeriesForPath(plottedVoltageSeries, plot, visibleRange.visibleSpanMs);
            renderedVoltageSeries = voltagePathSeries;

            QPainterPath voltagePath;
            bool hasVoltagePoint = false;
            for(const auto& point : voltagePathSeries)
            {
                const QPointF pt = toVoltagePoint(point.first, point.second);
                if(!hasVoltagePoint)
                {
                    voltagePath.moveTo(pt);
                    hasVoltagePoint = true;
                }
                else
                {
                    voltagePath.lineTo(pt);
                }
            }

            if(!voltagePath.isEmpty())
            {
                p.setPen(QPen(QColor(90, 90, 90, 210), 1, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(voltagePath);
            }

            std::optional<QPointF> highlightedVoltagePoint;
            if (hoveredVoltagePoint.has_value())
                highlightedVoltagePoint = hoveredVoltagePoint;
            if (highlightedVoltagePoint.has_value() && plot.contains(*highlightedVoltagePoint))
            {
                p.setPen(QPen(QColor(55, 55, 55), 1));
                p.setBrush(QColor(255, 255, 255, 230));
                p.drawEllipse(*highlightedVoltagePoint, 3.5, 3.5);
            }

            for(const auto& point : voltagePathSeries)
            {
                const qint64 t = point.first;
                if(t < viewMinTime || t > viewMaxTime)
                    continue;
                const QPointF pt = toVoltagePoint(t, point.second);
                if(!plot.contains(pt))
                    continue;
                voltageTooltipAnchors.push_back({pt, point.second});
            }

            // Right Y axis for voltage (fixed 0..5 V).
            p.setPen(QPen(QColor(50, 50, 50), 1));
            p.drawLine(QPointF(plot.right(), plot.top()), QPointF(plot.right(), plot.bottom()));
            auto yForU = [&](double u) {
                return plot.bottom() - ((u - minU) / (maxU - minU)) * plot.height();
            };
            voltageAxisVisible = true;
            voltageAxisMin = minU;
            voltageAxisMax = maxU;
            voltageAxisYTop = yForU(maxU);
            voltageAxisYBottom = yForU(minU);
        }
        else
        {
            renderedVoltageSeries.clear();
        }

        const std::optional<RulerPoint> effectiveHoveredPoint =
            (hoveredPlotCursorPos.has_value() && plot.contains(*hoveredPlotCursorPos))
                ? PickRulerPoint(*hoveredPlotCursorPos)
                : std::nullopt;

        // Concentration points are hidden while smoothing is enabled or when point density is too high.
        if(showConcentrationMarkers)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(40, 120, 220, 190));
            for(int i = firstIdx; i >= 0 && i <= lastIdx; ++i)
            {
                const auto& sample = samples.at(i);
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if(t < viewMinTime || t > viewMaxTime)
                    continue;
                const QPointF pt = toPoint(t, sample.concentration);
                p.drawEllipse(pt, 2.0, 2.0);
                if(plot.contains(pt))
                {
                    sampleTooltipAnchors.push_back(
                        {pt, trTrend("Концентрация: %1 %2\n%3")
                                 .arg(sample.concentration, 0, 'f', 3)
                                 .arg(yUnits)
                                 .arg(formatTimeInfo(sample.time))});
                }
            }
        }

        // Event markers:
        // - normal mode: colored diamonds
        // - smoothing mode: thin vertical lines (exact event time on X axis)
        auto smoothedYAt = [&](qint64 tMs, double fallbackY) {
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
        };
        auto nearestThresholdCrossingTime = [&](qint64 eventMs, double thresholdValue) {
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
        };
        for(const auto& eventPoint : eventPoints)
        {
            qint64 t = eventPoint.time.toMSecsSinceEpoch();
            if(t < viewMinTime || t > viewMaxTime)
                continue;
            double eventY = useMovingAverage ? smoothedYAt(t, eventPoint.concentration) : eventPoint.concentration;
            const bool snapToThreshold = ShouldSnapEventToThreshold(eventPoint);
            if(snapToThreshold && eventPoint.thresholdLevel == 1)
            {
                if(threshold1.has_value())
                {
                    eventY = *threshold1;
                    if(useMovingAverage)
                        t = nearestThresholdCrossingTime(t, *threshold1);
                }
            }
            else if(snapToThreshold && eventPoint.thresholdLevel == 2)
            {
                if(threshold2.has_value())
                {
                    eventY = *threshold2;
                    if(useMovingAverage)
                        t = nearestThresholdCrossingTime(t, *threshold2);
                }
            }
            const QPointF pt = toPoint(t, eventY);
            const QColor eventColor = EventColor(eventPoint);
            if(useMovingAverage)
            {
                const double snappedX = std::floor(pt.x()) + 0.5;
                p.setPen(QPen(eventColor, 1));
                p.drawLine(QPointF(snappedX, plot.top()), QPointF(snappedX, plot.bottom()));
                p.setPen(QPen(QColor(255, 255, 255), 1));
                const QPointF anchor(snappedX, plot.top() + 8.0);
                if(plot.contains(anchor))
                {
                    markerTooltipAnchors.push_back(
                        {anchor, trTrend("Событие: %1\n%2")
                                     .arg(eventPoint.text)
                                     .arg(formatTimeInfo(eventPoint.time))});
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
                markerTooltipAnchors.push_back(
                    {pt, trTrend("Событие: %1\n%2")
                             .arg(eventPoint.text)
                             .arg(formatTimeInfo(eventPoint.time))});
            }
        }
        auto drawRulerMarker = [&](const RulerPoint& point, const QColor& color, const QString& label) {
            const QPointF concentrationPoint = toPoint(point.timeMs, point.concentration);
            const qreal x = concentrationPoint.x();
            p.setPen(QPen(color, 1, Qt::DashLine));
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));

            p.setPen(QPen(color.darker(135), 2));
            p.setBrush(Qt::white);
            p.drawEllipse(concentrationPoint, 4.0, 4.0);

            const QRectF labelRect(x - 14.0, plot.top() + 6.0, 28.0, 18.0);
            p.fillRect(labelRect.adjusted(-2.0, 0.0, 2.0, 0.0), QColor(255, 255, 255, 225));
            p.setPen(QPen(color.darker(150), 1));
            p.drawText(labelRect, Qt::AlignCenter, label);
        };

        if (rulerA.has_value() && rulerB.has_value())
        {
            const qreal ax = toPoint(rulerA->timeMs, rulerA->concentration).x();
            const qreal bx = toPoint(rulerB->timeMs, rulerB->concentration).x();
            const QRectF bandRect(std::min(ax, bx),
                                  plot.top(),
                                  std::abs(bx - ax),
                                  plot.height());
            p.fillRect(bandRect, QColor(245, 197, 24, 22));
        }
        if (rulerA.has_value())
            drawRulerMarker(*rulerA, QColor(217, 119, 6), "A");
        if (rulerB.has_value())
            drawRulerMarker(*rulerB, QColor(5, 150, 105), "B");
        if (effectiveHoveredPoint.has_value())
        {
            const QPointF cursorPoint = toPoint(effectiveHoveredPoint->timeMs, effectiveHoveredPoint->concentration);
            const QColor crosshairColor(13, 148, 136, 180);
            p.setPen(QPen(crosshairColor, 1, Qt::DashLine));
            p.drawLine(QPointF(cursorPoint.x(), plot.top()), QPointF(cursorPoint.x(), plot.bottom()));
            p.drawLine(QPointF(plot.left(), cursorPoint.y()), QPointF(plot.right(), cursorPoint.y()));
            p.setPen(QPen(crosshairColor.darker(140), 1));
            p.setBrush(QColor(255, 255, 255, 230));
            p.drawEllipse(cursorPoint, 3.5, 3.5);
        }
        p.restore();

        if (effectiveHoveredPoint.has_value())
        {
            const QPointF cursorPoint = toPoint(effectiveHoveredPoint->timeMs, effectiveHoveredPoint->concentration);
            const QRectF leftLabelRect(4.0, cursorPoint.y() - 10.0, plot.left() - 10.0, 20.0);
            p.fillRect(leftLabelRect.adjusted(0.0, 0.0, -4.0, 0.0), QColor(240, 253, 250, 240));
            p.setPen(QPen(QColor(15, 118, 110), 1));
            p.drawText(leftLabelRect.adjusted(0.0, 0.0, -6.0, 0.0),
                       Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(effectiveHoveredPoint->concentration, 'f', 3));

            const QRectF bottomLabelRect(cursorPoint.x() - 42.0, plot.bottom() + 26.0, 84.0, 18.0);
            p.fillRect(bottomLabelRect, QColor(240, 253, 250, 240));
            p.drawText(bottomLabelRect,
                       Qt::AlignHCenter | Qt::AlignVCenter,
                       effectiveHoveredPoint->time.time().toString("HH:mm:ss"));
        }

        if (voltageAxisVisible)
        {
            const qreal axisX = plot.right() + 10.0;
            const qreal textLeft = axisX + 8.0;
            const qreal textWidth = std::max<qreal>(42.0, rect().right() - textLeft - 4.0);
            const double axisRange = std::max(1e-9, voltageAxisMax - voltageAxisMin);
            auto yForAxisVoltage = [&](double u) -> qreal {
                const double alpha = (u - voltageAxisMin) / axisRange;
                return voltageAxisYBottom - std::clamp(alpha, 0.0, 1.0) * (voltageAxisYBottom - voltageAxisYTop);
            };

            p.setPen(QPen(QColor(50, 50, 50), 1));
            p.drawLine(QPointF(axisX, plot.top()), QPointF(axisX, plot.bottom()));

            static constexpr double kVoltageTickStep = 0.25;
            const double tickStart = std::ceil(voltageAxisMin / kVoltageTickStep) * kVoltageTickStep;
            const double tickEnd = std::floor(voltageAxisMax / kVoltageTickStep) * kVoltageTickStep;
            p.setPen(QPen(QColor(45, 45, 45), 1));
            for (double tick = tickStart; tick <= tickEnd + 1e-9; tick += kVoltageTickStep)
            {
                const qreal y = yForAxisVoltage(tick);
                const bool majorTick = std::fmod(std::round(tick * 100.0), 50.0) == 0.0;
                p.drawLine(QPointF(axisX - (majorTick ? 5.0 : 3.0), y), QPointF(axisX, y));
                if (majorTick)
                {
                    p.drawText(QRectF(textLeft, y - 10, textWidth, 20),
                               Qt::AlignLeft | Qt::AlignVCenter,
                               QString::number(tick, 'f', 2));
                }
            }
            const QRectF axisTitleRect(textLeft, plot.top() - 18.0, 46.0, 16.0);
            p.fillRect(axisTitleRect.adjusted(-2.0, 0.0, 2.0, 0.0), QColor(248, 250, 252, 235));
            p.setPen(QPen(QColor(71, 85, 105), 1));
            p.drawText(axisTitleRect, Qt::AlignLeft | Qt::AlignVCenter, trTrend("U, В"));

            if (effectiveHoveredPoint.has_value())
            {
                const double hoveredVoltage = std::clamp(effectiveHoveredPoint->voltage, voltageAxisMin, voltageAxisMax);
                const qreal y = yForAxisVoltage(hoveredVoltage);
                const QColor crosshairColor(13, 148, 136, 180);
                p.setPen(QPen(crosshairColor, 1, Qt::DashLine));
                p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

                const double voltageX = plot.left() +
                    (static_cast<double>(effectiveHoveredPoint->timeMs - viewMinTime) /
                     static_cast<double>(viewMaxTime - viewMinTime)) *
                        plot.width();
                const QPointF voltagePoint(voltageX, y);
                if (plot.contains(voltagePoint))
                {
                    p.setPen(QPen(crosshairColor.darker(140), 1));
                    p.setBrush(QColor(255, 255, 255, 230));
                    p.drawEllipse(voltagePoint, 3.5, 3.5);
                }

                p.setPen(QPen(QColor(15, 118, 110), 1));
                p.drawLine(QPointF(axisX - 7, y), QPointF(axisX + 2, y));
                const qreal labelTop = std::clamp(y - 10.0, plot.top(), plot.bottom() - 20.0);
                const QRectF labelRect(textLeft, labelTop, textWidth, 20.0);
                p.fillRect(labelRect.adjusted(-2.0, 0.0, 0.0, 0.0), QColor(240, 253, 250, 240));
                p.drawText(labelRect,
                           Qt::AlignLeft | Qt::AlignVCenter,
                           QString::number(hoveredVoltage, 'f', 3));
            }
            else if(hoveredVoltageY.has_value())
            {
                const qreal y = std::clamp(*hoveredVoltageY, plot.top(), plot.bottom());
                const QColor crosshairColor(13, 148, 136, 180);
                p.setPen(QPen(crosshairColor, 1, Qt::DashLine));
                p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
                if (hoveredVoltagePoint.has_value())
                {
                    p.setPen(QPen(crosshairColor.darker(140), 1));
                    p.setBrush(QColor(255, 255, 255, 230));
                    p.drawEllipse(*hoveredVoltagePoint, 3.5, 3.5);
                }
                p.setPen(QPen(QColor(15, 118, 110), 1));
                p.drawLine(QPointF(axisX - 7, y), QPointF(axisX + 2, y));
                if (hoveredVoltageValue.has_value())
                {
                    const qreal labelTop = std::clamp(y - 10.0, plot.top(), plot.bottom() - 20.0);
                    const QRectF labelRect(textLeft, labelTop, textWidth, 20.0);
                    p.fillRect(labelRect.adjusted(-2.0, 0.0, 0.0, 0.0), QColor(240, 253, 250, 240));
                    p.drawText(labelRect,
                               Qt::AlignLeft | Qt::AlignVCenter,
                               QString::number(*hoveredVoltageValue, 'f', 3));
                }
            }
        }
        else
        {
            hoveredVoltageY.reset();
            hoveredVoltageValue.reset();
            const QRectF toggleRect = VoltageToggleRect();
            p.setPen(QPen(QColor(175, 180, 188), 1));
            p.drawText(toggleRect.adjusted(0, 0, -2, 0), Qt::AlignCenter, "U");
        }

        const double leftSec = static_cast<double>(viewMinTime - dataMinTime) / 1000.0;
        const double rightSec = static_cast<double>(viewMaxTime - dataMinTime) / 1000.0;
        const QString modeText = followLatest ? trTrend("РЕАЛЬНОЕ ВРЕМЯ") : trTrend("ИСТОРИЯ");
        p.drawText(QRectF(plot.left(), 2, plot.width() - 240, 16), Qt::AlignLeft,
                   QString("%1  [%2 с .. %3 с]").arg(modeText)
                       .arg(leftSec, 0, 'f', 1)
                       .arg(rightSec, 0, 'f', 1));

        UpdateStatsLabel(samples);
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        if(event->button() == Qt::MiddleButton)
        {
            // Quick jump to latest window.
            followLatest = true;
            update();
            event->accept();
            return;
        }

        if(event->button() == Qt::LeftButton && plotArea.contains(event->position()))
        {
            const std::optional<RulerHandle> handle = HitTestRulerHandle(event->position());
            if (handle.has_value())
            {
                activeRulerHandle = *handle;
                setCursor(Qt::SizeHorCursor);
                event->accept();
                return;
            }
            leftPressActive = true;
            leftPressPos = event->position();
            lastDragPos = event->position();
            panRemainderMs = 0.0;
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && activeRulerHandle != RulerHandle::None)
        {
            activeRulerHandle = RulerHandle::None;
            unsetCursor();
            event->accept();
            return;
        }

        if(event->button() == Qt::LeftButton && leftPressActive && !dragging)
        {
            leftPressActive = false;
            if(plotArea.contains(event->position()))
            {
                const std::optional<RulerPoint> point = PickRulerPoint(event->position());
                if(point.has_value())
                    ApplyRulerPoint(*point);
            }
            event->accept();
            return;
        }

        if(event->button() == Qt::LeftButton && dragging)
        {
            dragging = false;
            leftPressActive = false;
            unsetCursor();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        auto setHoveredVoltage = [this](std::optional<QPointF> point, std::optional<qreal> y, std::optional<double> value) {
            const bool changed =
                (hoveredVoltageY.has_value() != y.has_value()) ||
                (hoveredVoltageY.has_value() && y.has_value() && std::abs(*hoveredVoltageY - *y) > 0.5) ||
                (hoveredVoltageValue.has_value() != value.has_value()) ||
                (hoveredVoltageValue.has_value() && value.has_value() &&
                 std::abs(*hoveredVoltageValue - *value) > 1e-6);
            SetHoveredVoltagePoint(point);
            hoveredVoltageY = y;
            hoveredVoltageValue = value;
            if(changed)
                update();
        };

        const QPointF cursor = event->position();
        if (plotArea.contains(cursor) && !dragging)
            SetHoveredPlotCursorPos(cursor);
        else if (activeRulerHandle == RulerHandle::None)
            SetHoveredPlotCursorPos(std::nullopt);

        if (activeRulerHandle != RulerHandle::None)
        {
            const std::optional<RulerPoint> point = PickRulerPoint(event->position());
            if (point.has_value())
            {
                SetHoveredPlotCursorPos(event->position());
                if (activeRulerHandle == RulerHandle::A)
                    SetRulerPointA(*point);
                else
                    SetRulerPointB(*point);
            }
            event->accept();
            return;
        }

        if(leftPressActive && !dragging && plotArea.contains(event->position()))
        {
            const QPointF delta = event->position() - leftPressPos;
            if((delta.x() * delta.x() + delta.y() * delta.y()) >= (kDragStartDistancePx * kDragStartDistancePx))
            {
                dragging = true;
                leftPressActive = false;
                followLatest = false;
                setCursor(Qt::ClosedHandCursor);
                QToolTip::hideText();
                setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
                SetHoveredPlotCursorPos(std::nullopt);
            }
        }

        if(dragging && plotArea.width() > 1.0)
        {
            const double dx = event->position().x() - lastDragPos.x();
            const qint64 span = viewMaxTime - viewMinTime;
            if(span > 0)
            {
                const double msPerPixel = static_cast<double>(span) / plotArea.width();
                panRemainderMs += -dx * msPerPixel;
                const qint64 shift = static_cast<qint64>(std::llround(panRemainderMs));
                if(shift != 0)
                {
                    panRemainderMs -= static_cast<double>(shift);
                    viewMinTime += shift;
                    viewMaxTime += shift;
                    if(viewMinTime < dataMinTime)
                    {
                        const qint64 corr = dataMinTime - viewMinTime;
                        viewMinTime += corr;
                        viewMaxTime += corr;
                    }
                    if(viewMaxTime > dataMaxTime)
                    {
                        const qint64 corr = viewMaxTime - dataMaxTime;
                        viewMinTime -= corr;
                        viewMaxTime -= corr;
                    }
                }
            }
            lastDragPos = event->position();
            update();
            event->accept();
            return;
        }

        constexpr double radius = 8.0;
        constexpr double radiusSquared = radius * radius;
        if (HitTestRulerHandle(cursor).has_value())
        {
            setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
            if (!dragging)
                setCursor(Qt::SizeHorCursor);
            QToolTip::hideText();
            return;
        }
        for(const auto& marker : markerTooltipAnchors)
        {
            const QPointF delta = marker.first - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
                QToolTip::showText(event->globalPosition().toPoint(), marker.second, this);
                return;
            }
        }
        for(const auto& sample : sampleTooltipAnchors)
        {
            const QPointF delta = sample.first - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
                QToolTip::showText(event->globalPosition().toPoint(), sample.second, this);
                return;
            }
        }
        for(const auto& sample : voltageTooltipAnchors)
        {
            const QPointF delta = sample.point - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                setHoveredVoltage(sample.point, sample.point.y(), sample.voltage);
                QToolTip::hideText();
                return;
            }
        }
        if(VoltageToggleRect().contains(cursor))
        {
            setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
            if(!dragging)
                setCursor(Qt::PointingHandCursor);
            QToolTip::showText(event->globalPosition().toPoint(), VoltageToggleTooltip(), this);
            return;
        }
        if(!dragging && (QWidget::cursor().shape() == Qt::PointingHandCursor || QWidget::cursor().shape() == Qt::SizeHorCursor))
            unsetCursor();
        setHoveredVoltage(std::nullopt, std::nullopt, std::nullopt);
        QToolTip::hideText();
        QWidget::mouseMoveEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        SetHoveredPlotCursorPos(std::nullopt);
        SetHoveredVoltagePoint(std::nullopt);
        hoveredVoltageY.reset();
        hoveredVoltageValue.reset();
        QToolTip::hideText();
        QWidget::leaveEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        if(event->button() == Qt::LeftButton && VoltageToggleRect().contains(event->position()))
        {
            showVoltage = !showVoltage;
            if(voltageVisibilityChangedCallback)
                voltageVisibilityChangedCallback(showVoltage);
            unsetCursor();
            update();
            QToolTip::showText(event->globalPosition().toPoint(), VoltageToggleTooltip(), this);
            event->accept();
            return;
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    void wheelEvent(QWheelEvent* event) override
    {
        if(!plotArea.contains(event->position()) || !viewInitialized)
        {
            QWidget::wheelEvent(event);
            return;
        }

        const qint64 span = viewMaxTime - viewMinTime;
        if(span <= 0)
        {
            QWidget::wheelEvent(event);
            return;
        }

        const double steps = static_cast<double>(event->angleDelta().y()) / 120.0;
        if(std::abs(steps) < 1e-9)
        {
            QWidget::wheelEvent(event);
            return;
        }

        qint64 secondsPerStep = 1;
        const auto mods = event->modifiers();
        if((mods & Qt::ControlModifier) && (mods & Qt::ShiftModifier))
            secondsPerStep = 30;
        else if(mods & Qt::ShiftModifier)
            secondsPerStep = 10;
        else if(mods & Qt::ControlModifier)
            secondsPerStep = 5;

        const qint64 deltaSpan = static_cast<qint64>(std::llround(steps * 1000.0 * static_cast<double>(secondsPerStep)));
        qint64 newSpan = span - deltaSpan; // up -> smaller window (zoom in)
        newSpan = std::clamp(newSpan, kMinWindowMs, kMaxWindowMs);

        const double ratioRaw = (event->position().x() - plotArea.left()) / plotArea.width();
        const double ratio = std::clamp(ratioRaw, 0.0, 1.0);
        const qint64 anchor = viewMinTime + static_cast<qint64>(std::llround(static_cast<double>(span) * ratio));

        qint64 newMin = anchor - static_cast<qint64>(std::llround(static_cast<double>(newSpan) * ratio));
        qint64 newMax = newMin + newSpan;
        if(newMax > dataMaxTime)
        {
            newMax = dataMaxTime;
            newMin = newMax - newSpan;
        }

        viewMinTime = newMin;
        viewMaxTime = newMax;
        followLatest = ((dataMaxTime - viewMaxTime) <= std::max<qint64>(1000, newSpan / 50));
        update();
        event->accept();
    }

    void contextMenuEvent(QContextMenuEvent* event) override
    {
        if (samplesPtr == nullptr || samplesPtr->isEmpty())
        {
            event->ignore();
            return;
        }

        QMenu menu(this);
        const std::optional<RulerPoint> clickedPoint =
            plotArea.contains(event->pos()) ? PickRulerPoint(event->pos()) : std::nullopt;
        QAction* setAAction = nullptr;
        QAction* setBAction = nullptr;
        QAction* clearRulerAction = nullptr;
        bool hasRulerActions = false;
        if (clickedPoint.has_value())
        {
            setAAction = menu.addAction(trTrend("Поставить A здесь"));
            setBAction = menu.addAction(trTrend("Поставить B здесь"));
            hasRulerActions = true;
        }
        if (rulerA.has_value() || rulerB.has_value())
        {
            clearRulerAction = menu.addAction(trTrend("Сбросить A/B"));
            hasRulerActions = true;
        }
        if (hasRulerActions)
            menu.addSeparator();
        QAction* exportAction = menu.addAction(trTrend("Экспорт в CSV"));
        QAction* selected = menu.exec(event->globalPos());
        if (selected == setAAction && clickedPoint.has_value())
            SetRulerPointA(*clickedPoint);
        else if (selected == setBAction && clickedPoint.has_value())
            SetRulerPointB(*clickedPoint);
        else if (selected == clearRulerAction)
            ClearRuler();
        else if (selected == exportAction && exportCsvCallback)
            exportCsvCallback();
        event->accept();
    }

private:
    void SetHoveredPlotCursorPos(std::optional<QPointF> point)
    {
        const bool changed =
            (hoveredPlotCursorPos.has_value() != point.has_value()) ||
            (hoveredPlotCursorPos.has_value() && point.has_value() &&
             (std::abs(hoveredPlotCursorPos->x() - point->x()) > 0.5 ||
              std::abs(hoveredPlotCursorPos->y() - point->y()) > 0.5));
        hoveredPlotCursorPos = std::move(point);
        if (changed)
            update();
    }

    void SetHoveredVoltagePoint(std::optional<QPointF> point)
    {
        const bool changed =
            (hoveredVoltagePoint.has_value() != point.has_value()) ||
            (hoveredVoltagePoint.has_value() && point.has_value() &&
             (std::abs(hoveredVoltagePoint->x() - point->x()) > 0.5 ||
              std::abs(hoveredVoltagePoint->y() - point->y()) > 0.5));
        hoveredVoltagePoint = std::move(point);
        if (changed)
            update();
    }

    std::optional<double> InterpolateSeriesValue(const QVector<QPair<qint64, double>>& series, qint64 targetTime) const
    {
        if (series.isEmpty())
            return std::nullopt;

        const auto cmp = [](const QPair<qint64, double>& point, qint64 value) {
            return point.first < value;
        };
        auto it = std::lower_bound(series.begin(), series.end(), targetTime, cmp);
        if (it == series.begin())
            return it->second;
        if (it == series.end())
            return series.back().second;

        const auto& right = *it;
        const auto& left = *(it - 1);
        if (right.first == left.first)
            return right.second;

        const double alpha = static_cast<double>(targetTime - left.first) /
                             static_cast<double>(right.first - left.first);
        return left.second + (right.second - left.second) * std::clamp(alpha, 0.0, 1.0);
    }

    QPointF RulerPlotPoint(const RulerPoint& point) const
    {
        if (!plotArea.isValid() || !viewInitialized || std::abs(displayedMaxY - displayedMinY) < 1e-12)
            return {};

        const double x = plotArea.left() +
            (static_cast<double>(point.timeMs - viewMinTime) / static_cast<double>(viewMaxTime - viewMinTime)) * plotArea.width();
        const double y = plotArea.bottom() -
            ((point.concentration - displayedMinY) / (displayedMaxY - displayedMinY)) * plotArea.height();
        return {x, y};
    }

    std::optional<RulerHandle> HitTestRulerHandle(const QPointF& cursor) const
    {
        if (!plotArea.contains(cursor))
            return std::nullopt;

        auto distanceToHandle = [&](const RulerPoint& point) -> double {
            const QPointF markerPoint = RulerPlotPoint(point);
            const QPointF delta = markerPoint - cursor;
            const double markerDistance = std::sqrt(delta.x() * delta.x() + delta.y() * delta.y());
            const double lineDistance = std::abs(markerPoint.x() - cursor.x());
            return std::min(markerDistance, lineDistance);
        };

        const bool haveA = rulerA.has_value();
        const bool haveB = rulerB.has_value();
        if (!haveA && !haveB)
            return std::nullopt;

        static constexpr double kHandleHitRadiusPx = 8.0;
        const double distanceA = haveA ? distanceToHandle(*rulerA) : std::numeric_limits<double>::max();
        const double distanceB = haveB ? distanceToHandle(*rulerB) : std::numeric_limits<double>::max();
        const double bestDistance = std::min(distanceA, distanceB);
        if (bestDistance > kHandleHitRadiusPx)
            return std::nullopt;

        if (distanceA <= distanceB)
            return RulerHandle::A;
        return RulerHandle::B;
    }

    std::optional<RulerPoint> PickRulerPoint(const QPointF& cursor) const
    {
        if (samplesPtr == nullptr || samplesPtr->isEmpty() || plotArea.isEmpty() || !viewInitialized)
            return std::nullopt;

        const double normalizedX = std::clamp((cursor.x() - plotArea.left()) / plotArea.width(), 0.0, 1.0);
        const qint64 targetTime = viewMinTime + static_cast<qint64>(
            std::llround(normalizedX * static_cast<double>(viewMaxTime - viewMinTime)));

        const QVector<TrendSample>& samples = *samplesPtr;
        const auto cmp = [](const TrendSample& sample, qint64 value) {
            return sample.time.toMSecsSinceEpoch() < value;
        };

        auto it = std::lower_bound(samples.begin(), samples.end(), targetTime, cmp);
        int index = 0;
        if (it == samples.end())
        {
            index = samples.size() - 1;
        }
        else if (it == samples.begin())
        {
            index = 0;
        }
        else
        {
            const int rightIndex = static_cast<int>(std::distance(samples.begin(), it));
            const int leftIndex = rightIndex - 1;
            const qint64 leftDistance = std::llabs(samples.at(leftIndex).time.toMSecsSinceEpoch() - targetTime);
            const qint64 rightDistance = std::llabs(samples.at(rightIndex).time.toMSecsSinceEpoch() - targetTime);
            index = (leftDistance <= rightDistance) ? leftIndex : rightIndex;
        }

        const TrendSample& sample = samples.at(index);
        const qint64 sampleTimeMs = sample.time.toMSecsSinceEpoch();
        const double concentrationValue =
            InterpolateSeriesValue(renderedConcentrationSeries, sampleTimeMs).value_or(sample.concentration);
        const double voltageValue =
            InterpolateSeriesValue(renderedVoltageSeries, sampleTimeMs).value_or(sample.voltage);
        return RulerPoint{
            index,
            sampleTimeMs,
            sample.time,
            concentrationValue,
            voltageValue
        };
    }

    void SetRulerPointA(const RulerPoint& point)
    {
        rulerA = point;
        UpdateRulerReadout();
        update();
    }

    void SetRulerPointB(const RulerPoint& point)
    {
        rulerB = point;
        UpdateRulerReadout();
        update();
    }

    void ApplyRulerPoint(const RulerPoint& point)
    {
        if (!rulerA.has_value())
            SetRulerPointA(point);
        else if (!rulerB.has_value())
            SetRulerPointB(point);
        else
        {
            const qint64 distanceA = std::llabs(rulerA->timeMs - point.timeMs);
            const qint64 distanceB = std::llabs(rulerB->timeMs - point.timeMs);
            if (distanceA <= distanceB)
                SetRulerPointA(point);
            else
                SetRulerPointB(point);
        }
    }

    void ClearRuler()
    {
        rulerA.reset();
        rulerB.reset();
        UpdateRulerReadout();
        update();
    }

    void UpdateRulerReadout()
    {
        if (!rulerCallback)
            return;

        if (!rulerA.has_value() && !rulerB.has_value())
        {
            rulerCallback(BuildRulerHintHtml());
            return;
        }

        if (!rulerA.has_value() || !rulerB.has_value())
        {
            rulerCallback(trTrend("<span style='color:#4b5563;'>A/B-линейка: выберите вторую точку.</span>"));
            return;
        }

        rulerCallback(BuildRulerHtml(rulerA->time,
                                     rulerA->concentration,
                                     rulerA->voltage,
                                     rulerB->time,
                                     rulerB->concentration,
                                     rulerB->voltage,
                                     yUnits,
                                     showVoltage));
    }

    DataRefs ResolveDataRefs() const
    {
        static const QVector<TrendSample> kEmptySamples;
        static const QVector<TrendEventPoint> kEmptyEventPoints;
        return {(samplesPtr != nullptr) ? *samplesPtr : kEmptySamples,
                (eventPointsPtr != nullptr) ? *eventPointsPtr : kEmptyEventPoints};
    }

    void UpdateTimeBounds(const QVector<TrendSample>& samples)
    {
        qint64 minTime = samples.front().time.toMSecsSinceEpoch();
        qint64 maxTime = samples.back().time.toMSecsSinceEpoch();
        for(const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            minTime = std::min(minTime, t);
            maxTime = std::max(maxTime, t);
        }
        if(maxTime == minTime)
            maxTime = minTime + 1000;

        dataMinTime = minTime;
        dataMaxTime = maxTime;

        if(!viewInitialized)
        {
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - kMinWindowMs;
            viewInitialized = true;
            followLatest = true;
        }
        else if(followLatest)
        {
            qint64 window = viewMaxTime - viewMinTime;
            if(window < kMinWindowMs)
                window = kMinWindowMs;
            if(window > kMaxWindowMs)
                window = kMaxWindowMs;
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - window;
        }
        if(viewMaxTime > dataMaxTime)
        {
            const qint64 span = viewMaxTime - viewMinTime;
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - std::max<qint64>(kMinWindowMs, span);
        }
        if(viewMaxTime <= viewMinTime)
            viewMaxTime = viewMinTime + kMinWindowMs;
    }

    QPair<double, double> ComputeDisplayedYRange(const QVector<TrendSample>& samples)
    {
        double minY = 0.0;
        double maxY = 0.0;
        bool haveVisibleY = false;
        bool haveVisibleSamples = false;
        for(const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            if(t < viewMinTime || t > viewMaxTime)
                continue;
            haveVisibleSamples = true;
            if(!haveVisibleY)
            {
                minY = maxY = sample.concentration;
                haveVisibleY = true;
            }
            else
            {
                minY = std::min(minY, sample.concentration);
                maxY = std::max(maxY, sample.concentration);
            }
        }
        if(!haveVisibleSamples)
        {
            // If viewport went out of available history (for example after trimming),
            // snap back to the latest data window.
            const qint64 window = std::max<qint64>(kMinWindowMs, viewMaxTime - viewMinTime);
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - std::min(window, kMaxWindowMs);
            followLatest = true;
            for(const auto& sample : samples)
            {
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if(t < viewMinTime || t > viewMaxTime)
                    continue;
                if(!haveVisibleY)
                {
                    minY = maxY = sample.concentration;
                    haveVisibleY = true;
                }
                else
                {
                    minY = std::min(minY, sample.concentration);
                    maxY = std::max(maxY, sample.concentration);
                }
            }
        }
        if(!haveVisibleY)
        {
            minY = maxY = samples.back().concentration;
        }
        const double dataCenter = (minY + maxY) * 0.5;
        double targetSpan = std::max(0.02, (maxY - minY) * 1.15);
        if(std::abs(maxY - minY) < 1e-9)
            targetSpan = std::max(0.02, std::abs(dataCenter) * 0.03);

        if(!hasDisplayedYRange)
        {
            displayedMinY = dataCenter - targetSpan * 0.5;
            displayedMaxY = dataCenter + targetSpan * 0.5;
            hasDisplayedYRange = true;
        }
        else
        {
            double currentSpan = std::max(0.02, displayedMaxY - displayedMinY);
            double currentCenter = (displayedMinY + displayedMaxY) * 0.5;

            // Expand fast if we are close to clipping, shrink very slowly.
            const double innerMargin = currentSpan * 0.12;
            const double innerMin = displayedMinY + innerMargin;
            const double innerMax = displayedMaxY - innerMargin;
            const bool needExpand = (minY < innerMin) || (maxY > innerMax);

            if(needExpand)
            {
                const double requiredMin = minY - currentSpan * 0.10;
                const double requiredMax = maxY + currentSpan * 0.10;
                displayedMinY = std::min(displayedMinY, requiredMin);
                displayedMaxY = std::max(displayedMaxY, requiredMax);
                currentSpan = std::max(0.02, displayedMaxY - displayedMinY);
                currentCenter = (displayedMinY + displayedMaxY) * 0.5;
            }
            else
            {
                // Gentle stabilization in normal mode to avoid vertical bouncing.
                currentSpan += (targetSpan - currentSpan) * 0.02;
                const double centerDeadband = currentSpan * 0.05;
                const double deltaCenter = dataCenter - currentCenter;
                if(std::abs(deltaCenter) > centerDeadband)
                    currentCenter += deltaCenter * 0.05;
            }

            displayedMinY = currentCenter - currentSpan * 0.5;
            displayedMaxY = currentCenter + currentSpan * 0.5;
        }
        return {displayedMinY, displayedMaxY};
    }

    VisibleSampleRange ComputeVisibleSampleRange(const QVector<TrendSample>& samples, const QRectF& plot) const
    {
        VisibleSampleRange range;
        const int sampleCount = static_cast<int>(samples.size());
        for(int i = 0; i < sampleCount; ++i)
        {
            const qint64 t = samples.at(i).time.toMSecsSinceEpoch();
            if(t >= viewMinTime && range.firstIdx == -1)
                range.firstIdx = i;
            if(t <= viewMaxTime)
                range.lastIdx = i;
        }

        if(range.firstIdx == -1)
        {
            if(sampleCount > 0 && samples.front().time.toMSecsSinceEpoch() > viewMaxTime)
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
            if(t >= viewMinTime && t <= viewMaxTime)
                ++range.visibleCount;
        }

        range.visibleSpanMs = std::max<qint64>(1, viewMaxTime - viewMinTime);
        const double zoomFactorX = static_cast<double>(range.visibleSpanMs) / static_cast<double>(kMinWindowMs);
        range.useMovingAverage = (zoomFactorX > 1.0) && (range.visibleCount > 8);
        const int maxConcentrationMarkers = std::max(80, static_cast<int>(std::floor(plot.width() * 0.75)));
        range.showConcentrationMarkers = !range.useMovingAverage && (range.visibleCount <= maxConcentrationMarkers);
        range.averageWindow = std::clamp(static_cast<int>(std::lround(zoomFactorX * 2.0)), 3, 60);
        return range;
    }

    QVector<QPair<qint64, double>> BuildPlottedSeries(
        const QVector<TrendSample>& samples,
        const VisibleSampleRange& range,
        const std::function<double(const TrendSample&)>& selector) const
    {
        std::deque<double> averageBuf;
        double averageSum = 0.0;
        QVector<QPair<qint64, double>> plottedSeries;
        plottedSeries.reserve(std::max(0, range.lastIdx - range.firstIdx + 1));
        for(int i = range.firstIdx; i >= 0 && i <= range.lastIdx; ++i)
        {
            const auto& sample = samples.at(i);
            const double sourceValue = selector(sample);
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

    QVector<QPair<qint64, double>> DecimateSeriesForPath(const QVector<QPair<qint64, double>>& source,
                                                         const QRectF& plot,
                                                         qint64 visibleSpanMs) const
    {
        const int widthBuckets = std::max(1, static_cast<int>(std::floor(plot.width())));
        if(source.size() <= widthBuckets * 6)
            return source;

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
        QVector<QPair<qint64, double>> result;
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
            const double normalizedX = static_cast<double>(point.first - viewMinTime) / static_cast<double>(visibleSpanMs);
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

    std::pair<std::optional<double>, std::optional<double>> ExtractThresholds(const QVector<TrendEventPoint>& eventPoints) const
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

    QString FormatMetricValue(const QString& key, const QString& text, qint64 nowMs)
    {
        const auto it = previousMetricTexts.constFind(key);
        if (it != previousMetricTexts.cend() && it.value() != text)
            metricHighlightUntilMs.insert(key, nowMs + kMetricHighlightMs);

        previousMetricTexts.insert(key, text);

        const bool highlighted = metricHighlightUntilMs.value(key, 0) > nowMs;
        return QString("<span style='%1'>%2</span>")
            .arg(MetricBadgeStyle(highlighted), text.toHtmlEscaped());
    }

    void UpdateStatsLabel(const QVector<TrendSample>& samples)
    {
        if(!statsCallback)
            return;

        double concentrationMin = std::numeric_limits<double>::max();
        double concentrationMax = std::numeric_limits<double>::lowest();
        double concentrationSum = 0.0;
        double concentrationSumSq = 0.0;
        double voltageMin = std::numeric_limits<double>::max();
        double voltageMax = std::numeric_limits<double>::lowest();
        double voltageSum = 0.0;
        double voltageSumSq = 0.0;
        int count = 0;
        bool haveFirst = false;
        double firstValue = 0.0;
        double lastValue = 0.0;
        double firstVoltage = 0.0;
        double lastVoltage = 0.0;
        qint64 firstTime = 0;
        qint64 lastTime = 0;

        for(const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            if(t < viewMinTime || t > viewMaxTime)
                continue;

            const double concentration = sample.concentration;
            const double voltage = sample.voltage;
            concentrationMin = std::min(concentrationMin, concentration);
            concentrationMax = std::max(concentrationMax, concentration);
            concentrationSum += concentration;
            concentrationSumSq += concentration * concentration;
            voltageMin = std::min(voltageMin, voltage);
            voltageMax = std::max(voltageMax, voltage);
            voltageSum += voltage;
            voltageSumSq += voltage * voltage;
            ++count;

            if(!haveFirst)
            {
                haveFirst = true;
                firstValue = concentration;
                firstVoltage = voltage;
                firstTime = t;
            }
            lastValue = concentration;
            lastVoltage = voltage;
            lastTime = t;
        }

        if(count == 0)
        {
            previousMetricTexts.clear();
            metricHighlightUntilMs.clear();
            const QString concentrationRow = MetricRowHtml("C",
                                                           yUnits,
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml(),
                                                           EmptyMetricBadgeHtml());
            const QString voltageRow = showVoltage
                ? MetricRowHtml("U",
                                "V",
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml(),
                                EmptyMetricBadgeHtml())
                : QString();
            statsCallback(
                QString(
                "<table style='border-collapse:separate; border-spacing:0 3px; color:#404040;'>"
                "%1%2"
                "</table>")
                    .arg(concentrationRow, voltageRow));
            return;
        }

        const double avgConcentration = concentrationSum / static_cast<double>(count);
        const double avgVoltage = voltageSum / static_cast<double>(count);
        const double rangeConcentration = concentrationMax - concentrationMin;
        const double rangeVoltage = voltageMax - voltageMin;
        const double varianceConcentration = std::max(0.0,
                                                      (concentrationSumSq / static_cast<double>(count)) -
                                                      (avgConcentration * avgConcentration));
        const double varianceVoltage = std::max(0.0,
                                                (voltageSumSq / static_cast<double>(count)) -
                                                (avgVoltage * avgVoltage));
        const double stdConcentration = std::sqrt(varianceConcentration);
        const double stdVoltage = std::sqrt(varianceVoltage);

        QString concentrationDeltaText = "-";
        QString concentrationRateText = "-";
        QString voltageDeltaText = "-";
        QString voltageRateText = "-";
        if(haveFirst && lastTime > firstTime)
        {
            const double concentrationDelta = lastValue - firstValue;
            const double voltageDelta = lastVoltage - firstVoltage;
            const double minutes = static_cast<double>(lastTime - firstTime) / 60000.0;
            concentrationDeltaText = QString("%1 %2").arg(concentrationDelta, 0, 'f', 3).arg(yUnits);
            voltageDeltaText = QString("%1 V").arg(voltageDelta, 0, 'f', 3);
            if(minutes > 1e-9)
            {
                const double concentrationSlope = concentrationDelta / minutes;
                const double voltageSlope = voltageDelta / minutes;
                concentrationRateText = QString("%1 %2/min").arg(concentrationSlope, 0, 'f', 3).arg(yUnits);
                voltageRateText = QString("%1 V/min").arg(voltageSlope, 0, 'f', 3);
            }
        }

        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        const QString concentrationMinText = QString("%1 %2").arg(concentrationMin, 0, 'f', 3).arg(yUnits);
        const QString concentrationMaxText = QString("%1 %2").arg(concentrationMax, 0, 'f', 3).arg(yUnits);
        const QString concentrationAvgText = QString("%1 %2").arg(avgConcentration, 0, 'f', 3).arg(yUnits);
        const QString concentrationRangeText = QString("%1 %2").arg(rangeConcentration, 0, 'f', 3).arg(yUnits);
        const QString concentrationStdText = QString("%1 %2").arg(stdConcentration, 0, 'f', 3).arg(yUnits);
        const QString voltageMinText = QString("%1 V").arg(voltageMin, 0, 'f', 3);
        const QString voltageMaxText = QString("%1 V").arg(voltageMax, 0, 'f', 3);
        const QString voltageAvgText = QString("%1 V").arg(avgVoltage, 0, 'f', 3);
        const QString voltageRangeText = QString("%1 V").arg(rangeVoltage, 0, 'f', 3);
        const QString voltageStdText = QString("%1 V").arg(stdVoltage, 0, 'f', 3);
        const QString concentrationRow = MetricRowHtml("C",
                                                       yUnits,
                                                       FormatMetricValue("c_min", concentrationMinText, nowMs),
                                                       FormatMetricValue("c_max", concentrationMaxText, nowMs),
                                                       FormatMetricValue("c_avg", concentrationAvgText, nowMs),
                                                       FormatMetricValue("c_range", concentrationRangeText, nowMs),
                                                       FormatMetricValue("c_delta", concentrationDeltaText, nowMs),
                                                       FormatMetricValue("c_rate", concentrationRateText, nowMs),
                                                       FormatMetricValue("c_std", concentrationStdText, nowMs));
        const QString voltageRow = showVoltage
            ? MetricRowHtml("U",
                            "V",
                            FormatMetricValue("u_min", voltageMinText, nowMs),
                            FormatMetricValue("u_max", voltageMaxText, nowMs),
                            FormatMetricValue("u_avg", voltageAvgText, nowMs),
                            FormatMetricValue("u_range", voltageRangeText, nowMs),
                            FormatMetricValue("u_delta", voltageDeltaText, nowMs),
                            FormatMetricValue("u_rate", voltageRateText, nowMs),
                            FormatMetricValue("u_std", voltageStdText, nowMs))
            : QString();

        statsCallback(
            QString(
                "<table style='border-collapse:separate; border-spacing:0 3px; color:#404040;'>"
                "%1%2"
                "</table>")
                .arg(concentrationRow, voltageRow));
    }

    const QVector<TrendSample>* samplesPtr = nullptr;
    const QVector<TrendEventPoint>* eventPointsPtr = nullptr;
    QString yUnits;
    QVector<QPair<QPointF, QString>> markerTooltipAnchors;
    QVector<QPair<QPointF, QString>> sampleTooltipAnchors;
    QVector<VoltageHoverAnchor> voltageTooltipAnchors;
    QVector<QPair<qint64, double>> renderedConcentrationSeries;
    QVector<QPair<qint64, double>> renderedVoltageSeries;
    std::optional<QPointF> hoveredPlotCursorPos;
    std::optional<QPointF> hoveredVoltagePoint;
    std::optional<qreal> hoveredVoltageY;
    std::optional<double> hoveredVoltageValue;
    QRectF plotArea;
    qint64 dataMinTime = 0;
    qint64 dataMaxTime = 0;
    qint64 viewMinTime = 0;
    qint64 viewMaxTime = 0;
    bool viewInitialized = false;
    bool followLatest = true;
    bool dragging = false;
    bool leftPressActive = false;
    RulerHandle activeRulerHandle = RulerHandle::None;
    QPointF leftPressPos;
    QPointF lastDragPos;
    double panRemainderMs = 0.0;
    bool hasDisplayedYRange = false;
    double displayedMinY = 0.0;
    double displayedMaxY = 1.0;
    bool showVoltage = false;
    std::optional<RulerPoint> rulerA;
    std::optional<RulerPoint> rulerB;
    std::function<void(const QString&)> statsCallback;
    std::function<void(const QString&)> rulerCallback;
    std::function<void()> exportCsvCallback;
    std::function<void(bool)> voltageVisibilityChangedCallback;
    QHash<QString, QString> previousMetricTexts;
    QHash<QString, qint64> metricHighlightUntilMs;

    static constexpr qint64 kMinWindowMs = 30 * 1000;
    static constexpr qint64 kMaxWindowMs = 60 * 60 * 1000;
    static constexpr qint64 kMetricHighlightMs = 1200;
    static constexpr qreal kDragStartDistancePx = 5.0;
};

TrendWindow::TrendWindow(int deviceAddr, int sensorType, QWidget* parent)
    : QDialog(parent)
    , deviceAddr(deviceAddr)
    , sensorType(sensorType)
{
    setWindowFlags((windowFlags() & ~Qt::WindowContextHelpButtonHint) | Qt::WindowMinMaxButtonsHint);
    setWindowTitle(BuildWindowTitle());
    resize(900, 460);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    auto* hint = new QLabel(trTrend("Данные хранятся только в памяти до закрытия этого окна."), this);
    hint->setStyleSheet("color: #5a5a5a;");
    rootLayout->addWidget(hint);

    legendLabel = new QLabel(this);
    legendLabel->setTextFormat(Qt::RichText);
    legendLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    legendLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    legendLabel->setStyleSheet("color: #4b5563;");

    auto* statsLayout = new QHBoxLayout();
    statsLabel = new QLabel(this);
    statsLabel->setTextFormat(Qt::RichText);
    statsLabel->setStyleSheet("color: #404040;");
    statsLabel->setWordWrap(true);
    statsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statsLabel->setText(
        QString(
            "<table style='border-collapse:separate; border-spacing:0 3px; color:#404040;'>"
            "%1"
            "</table>")
            .arg(MetricRowHtml("C",
                               SensorUnits(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml(),
                               EmptyMetricBadgeHtml())));
    statsLayout->addWidget(statsLabel, 1);

    auto* metricsHelpButton = new QToolButton(this);
    metricsHelpButton->setText("?");
    metricsHelpButton->setAutoRaise(true);
    metricsHelpButton->setToolTip(trTrend("Короткая справка"));
    metricsHelpButton->setFixedWidth(24);
    metricsHelpButton->setPopupMode(QToolButton::InstantPopup);
    auto* helpMenu = new QMenu(metricsHelpButton);
    QAction* metricsHelpAction = helpMenu->addAction(trTrend("Метрики окна"));
    QAction* rulerHelpAction = helpMenu->addAction(trTrend("A/B-линейка"));
    QAction* navigationHelpAction = helpMenu->addAction(trTrend("Навигация по графику"));
    metricsHelpButton->setMenu(helpMenu);
    auto showHelpPopup = [metricsHelpButton](const QString& html) {
        QTimer::singleShot(0, metricsHelpButton, [metricsHelpButton, html]() {
            QWhatsThis::showText(
                metricsHelpButton->mapToGlobal(QPoint(metricsHelpButton->width(), metricsHelpButton->height())),
                html,
                metricsHelpButton);
        });
    };
    connect(metricsHelpAction, &QAction::triggered, this, [this, showHelpPopup]() {
        showHelpPopup(BuildMetricsQuickHelpHtml(SensorUnits()));
    });
    connect(rulerHelpAction, &QAction::triggered, this, [this, showHelpPopup]() {
        showHelpPopup(BuildRulerQuickHelpHtml(SensorUnits()));
    });
    connect(navigationHelpAction, &QAction::triggered, this, [showHelpPopup]() {
        showHelpPopup(BuildNavigationQuickHelpHtml());
    });
    statsLayout->addWidget(metricsHelpButton, 0, Qt::AlignTop);

    rootLayout->addLayout(statsLayout);
    plotWidget = new TrendPlotWidget(this);
    plotWidget->SetStatsCallback([this](const QString& text) {
        if (statsLabel != nullptr)
            statsLabel->setText(text);
    });
    plotWidget->SetRulerCallback([this](const QString& text) {
        if (rulerLabel != nullptr)
            rulerLabel->setText(text);
    });
    plotWidget->SetExportCsvCallback([this]() { ExportToCsv(); });
    plotWidget->SetVoltageVisibilityChangedCallback([this](bool showVoltage) { UpdateLegend(showVoltage); });
    rootLayout->addWidget(plotWidget, 1);

    rulerLabel = new QLabel(this);
    rulerLabel->setTextFormat(Qt::RichText);
    rulerLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rulerLabel->setWordWrap(true);
    rulerLabel->setStyleSheet("color: #374151;");
    rulerLabel->setText(BuildRulerHintHtml());

    auto* footerLayout = new QHBoxLayout();
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(12);
    footerLayout->addWidget(rulerLabel, 1);
    footerLayout->addWidget(legendLabel, 0, Qt::AlignRight | Qt::AlignVCenter);
    rootLayout->addLayout(footerLayout);

    UpdateLegend(false);
}

void TrendWindow::SetDeviceSerial(uint serial)
{
    if (deviceSerial == serial)
        return;
    deviceSerial = serial;
    setWindowTitle(BuildWindowTitle());
}

void TrendWindow::AppendSample(double concentration, double voltage, int newSensorType, uint16_t iFlags)
{
    sensorType = newSensorType;
    const auto now = QDateTime::currentDateTime();
    samples.push_back({now, concentration, voltage});

    const auto events = DetectEvents(iFlags, now, concentration);
    for (const auto& eventPoint : events)
        eventPoints.push_back(eventPoint);

    constexpr int maxSamples = 10000;
    constexpr int maxEvents = 3000;
    if (samples.size() > maxSamples)
        samples.remove(0, samples.size() - maxSamples);
    if (eventPoints.size() > maxEvents)
        eventPoints.remove(0, eventPoints.size() - maxEvents);

    if (samples.size() <= 1)
    {
        FlushPlotRefresh();
        return;
    }

    SchedulePlotRefresh();
}

void TrendWindow::SchedulePlotRefresh()
{
    if(refreshScheduled || plotWidget == nullptr)
        return;

    refreshScheduled = true;
    QTimer::singleShot(kPlotRefreshIntervalMs, this, [this]() {
        refreshScheduled = false;
        FlushPlotRefresh();
    });
}

void TrendWindow::FlushPlotRefresh()
{
    if(plotWidget == nullptr)
        return;
    plotWidget->SetData(samples, eventPoints, SensorUnits());
}

QString TrendWindow::SensorUnits() const
{
    if (sensorType == FLAG_CO_TYPE)
        return "ppm";
    return "vol.%";
}

QString TrendWindow::ExportCsvDefaultFileName() const
{
    return app::ui::services::TrendCsvExporter::DefaultFileName(deviceAddr, sensorType, deviceSerial);
}

QString TrendWindow::BuildWindowTitle() const
{
    if (deviceSerial > 0)
        return trTrend("Тренд датчика #%1 (SN %2)").arg(deviceAddr).arg(deviceSerial);
    return trTrend("Тренд датчика #%1").arg(deviceAddr);
}

QString TrendWindow::BuildLegendHtml(bool showVoltage) const
{
    QString legend =
        trTrend("<span style='color:#2878dc;'>■ Концентрация C(t)</span>"
                "   <span style='color:#b43c96;'>◆ События</span>");
    if (showVoltage)
    {
        legend += trTrend("   <span style='color:#5a5a5a;'>■ Напряжение U(t)</span>");
    }
    return legend;
}

void TrendWindow::UpdateLegend(bool showVoltage)
{
    if (legendLabel == nullptr)
        return;
    legendLabel->setText(BuildLegendHtml(showVoltage));
}

void TrendWindow::ExportToCsv()
{
    QString defaultPath = ExportCsvDefaultFileName();
    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        trTrend("Экспорт в CSV"),
        defaultPath,
        "CSV (*.csv)");
    if (selectedPath.isEmpty())
        return;

    app::ui::services::TrendCsvExporter::Export(samples, selectedPath);
}

QVector<TrendEventPoint> TrendWindow::DetectEvents(uint16_t currentFlags, const QDateTime& now, double concentration)
{
    QVector<TrendEventPoint> events;
    if (!previousFlags.has_value())
    {
        previousFlags = currentFlags;
        return events;
    }
    auto addEvent = [&](const QString& text,
                        int thresholdLevel = 0,
                        TrendEventCategory category = TrendEventCategory::General) {
        events.push_back({now, concentration, text, thresholdLevel, category});
    };
    const auto prev = protocol::model::SgitemData::_iFlags::fromUINT16(previousFlags.value());
    const auto curr = protocol::model::SgitemData::_iFlags::fromUINT16(currentFlags);

    const auto hasThreshold1 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.Threshold1 || f.Threshold2 || f.Overload;
    };
    const auto hasThreshold2 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.Threshold2 || f.Overload;
    };

    if (prev.Overload && !curr.Overload)
        addEvent(trTrend("Перегрузка снята"), 2, TrendEventCategory::GasThreshold);
    if (hasThreshold2(prev) && !hasThreshold2(curr))
        addEvent(trTrend("Порог 2 снят"), 2, TrendEventCategory::GasThreshold);
    if (hasThreshold1(prev) && !hasThreshold1(curr))
        addEvent(trTrend("Порог 1 снят"), 1, TrendEventCategory::GasThreshold);

    if (curr.Threshold1 && !hasThreshold1(prev))
        addEvent(trTrend("Порог 1"), 1, TrendEventCategory::GasThreshold);
    else if (curr.Threshold2 && !hasThreshold2(prev))
        addEvent(trTrend("Порог 2"), 2, TrendEventCategory::GasThreshold);
    else if (curr.Overload && !prev.Overload)
        addEvent(trTrend("Перегрузка"), 2, TrendEventCategory::GasThreshold);

    const auto hasTempThreshold1 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.TempThreshold1 || f.TempThreshold2;
    };
    const auto hasTempThreshold2 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.TempThreshold2;
    };

    if (hasTempThreshold2(prev) && !hasTempThreshold2(curr))
        addEvent(trTrend("Темп. порог 2 снят"), 0, TrendEventCategory::TemperatureThreshold);
    if (hasTempThreshold1(prev) && !hasTempThreshold1(curr))
        addEvent(trTrend("Темп. порог 1 снят"), 0, TrendEventCategory::TemperatureThreshold);

    if (curr.TempThreshold1 && !hasTempThreshold1(prev))
        addEvent(trTrend("Темп. порог 1"), 0, TrendEventCategory::TemperatureThreshold);
    else if (curr.TempThreshold2 && !hasTempThreshold2(prev))
        addEvent(trTrend("Темп. порог 2"), 0, TrendEventCategory::TemperatureThreshold);

    if (prev.ValveOpen != curr.ValveOpen)
        addEvent(curr.ValveOpen ? trTrend("Клапан открыт") : trTrend("Открытие клапана снято"), 0, TrendEventCategory::ValveState);
    if (prev.ValveClosed != curr.ValveClosed)
        addEvent(curr.ValveClosed ? trTrend("Клапан закрыт") : trTrend("Закрытие клапана снято"), 0, TrendEventCategory::ValveState);
    if (!prev.ValveBroken && curr.ValveBroken)
        addEvent(trTrend("Неисправность клапана"), 0, TrendEventCategory::ValveState);
    if (!prev.SensorBroken && curr.SensorBroken)
        addEvent(trTrend("Обрыв датчика"), 0, TrendEventCategory::Sensor);
    if (!prev.EndOfLife && curr.EndOfLife)
        addEvent(trTrend("Конец срока службы"), 0, TrendEventCategory::Sensor);

    previousFlags = currentFlags;
    return events;
}

} // namespace app::ui::trend











