#include "app/core/chart.h"

#include <QEvent>
#include <QPainter>
#include <algorithm>
#include <limits>

namespace app::core
{
PlotWidget::PlotWidget(QWidget* parent)
    : QWidget(parent)
{
    setAutoFillBackground(true);
    setStyleSheet("background: white;");
}

void PlotWidget::setLines(const QList<points_arr>& newLines)
{
    lines = newLines;
    update();
}

void PlotWidget::setAxesOnMax(bool enabled)
{
    axesOnMax = enabled;
    update();
}

void PlotWidget::setAxisLabels(const QString& xLabel, const QString& yLabel)
{
    axisXLabel = xLabel;
    axisYLabel = yLabel;
    update();
}

void PlotWidget::setShowPointLabels(bool enabled)
{
    showPointLabels = enabled;
    update();
}

void PlotWidget::setSecondaryAxes(
    bool enabled,
    const QString& xLabel,
    const QString& yLabel,
    double xMin,
    double xMax,
    double yMin,
    double yMax)
{
    secondaryAxesEnabled = enabled;
    secondaryXLabel = xLabel;
    secondaryYLabel = yLabel;
    secondaryXMin = xMin;
    secondaryXMax = xMax;
    secondaryYMin = yMin;
    secondaryYMax = yMax;
    update();
}

void PlotWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int topInset = secondaryAxesEnabled ? 24 : 10;
    const int rightInset = secondaryAxesEnabled ? 52 : 12;
    const QRectF area = rect().adjusted(42, topInset, -rightInset, -34);
    p.setPen(QPen(Qt::gray, 1));
    p.drawRect(area);

    if (lines.isEmpty())
        return;

    qreal minX = std::numeric_limits<qreal>::max();
    qreal minY = std::numeric_limits<qreal>::max();
    qreal maxX = std::numeric_limits<qreal>::lowest();
    qreal maxY = std::numeric_limits<qreal>::lowest();

    for (const points_arr& line : lines)
    {
        for (const QPointF& pt : line.points)
        {
            minX = std::min(minX, pt.x());
            minY = std::min(minY, pt.y());
            maxX = std::max(maxX, pt.x());
            maxY = std::max(maxY, pt.y());
        }
    }

    if (qFuzzyCompare(minX, maxX)) maxX += 1.0;
    if (qFuzzyCompare(minY, maxY)) maxY += 1.0;

    auto mapPoint = [&](const QPointF& pt) {
        const qreal nx = (pt.x() - minX) / (maxX - minX);
        const qreal ny = (pt.y() - minY) / (maxY - minY);
        return QPointF(area.left() + nx * area.width(), area.bottom() - ny * area.height());
    };

    p.setPen(QPen(QColor(225, 225, 225), 1, Qt::DashLine));
    for (int i = 1; i < 5; ++i)
    {
        const qreal x = area.left() + (area.width() * i) / 5.0;
        const qreal y = area.top() + (area.height() * i) / 5.0;
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }

    const qreal axisXValue = axesOnMax ? maxX : ((minX <= 0.0 && maxX >= 0.0) ? 0.0 : minX);
    const qreal axisYValue = axesOnMax ? maxY : ((minY <= 0.0 && maxY >= 0.0) ? 0.0 : minY);
    const qreal axisXPos = mapPoint(QPointF(axisXValue, minY)).x();
    const qreal axisYPos = mapPoint(QPointF(minX, axisYValue)).y();

    p.setPen(QPen(Qt::black, 1));
    p.drawLine(QPointF(axisXPos, area.top()), QPointF(axisXPos, area.bottom()));
    p.drawLine(QPointF(area.left(), axisYPos), QPointF(area.right(), axisYPos));

    p.setPen(Qt::black);
    p.drawText(QRectF(area.left(), area.bottom() + 12, area.width(), 16), Qt::AlignCenter, axisXLabel);
    p.drawText(QRectF(4, area.top() - 2, 34, 16), Qt::AlignLeft, axisYLabel);

    if (secondaryAxesEnabled)
    {
        p.setPen(QPen(QColor(60, 60, 60), 1));
        p.drawLine(QPointF(area.left(), area.top()), QPointF(area.right(), area.top()));
        p.drawLine(QPointF(area.right(), area.top()), QPointF(area.right(), area.bottom()));

        p.drawText(QRectF(area.left(), 4, area.width(), 14), Qt::AlignCenter, secondaryXLabel);
        p.drawText(QRectF(area.right() + 8, area.top() - 2, 30, 16), Qt::AlignLeft, secondaryYLabel);

        p.drawText(QPointF(area.left() + 2, area.top() - 6), QString::number(secondaryXMin, 'f', 1));
        p.drawText(QPointF(area.right() - 34, area.top() - 6), QString::number(secondaryXMax, 'f', 1));
        p.drawText(QPointF(area.right() + 8, area.bottom() + 4), QString::number(secondaryYMin, 'f', 3));
        p.drawText(QPointF(area.right() + 8, area.top() + 10), QString::number(secondaryYMax, 'f', 3));
    }

    for (const points_arr& line : lines)
    {
        QPolygonF poly;
        for (const QPointF& pt : line.points)
            poly << mapPoint(pt);

        if (poly.size() >= 2)
        {
            p.setPen(QPen(line.color, 2));
            p.drawPolyline(poly);
        }

        p.setPen(QPen(line.color, 1));
        p.setBrush(QBrush(line.color));
        for (int i = 0; i < poly.size(); ++i)
        {
            const QPointF& mappedPoint = poly.at(i);
            const bool hasValuePoints = line.valuePoints.size() == line.points.size();
            const QPointF& sourcePoint = hasValuePoints ? line.valuePoints.at(i) : line.points.at(i);
            const bool isZeroPoint = qFuzzyIsNull(sourcePoint.x()) && qFuzzyIsNull(sourcePoint.y());
            const bool isMarkerPoint = (line.markerCount < 0)
                ? (i >= line.markerOffset)
                : (i >= line.markerOffset && i < (line.markerOffset + line.markerCount));
            if (isMarkerPoint && !isZeroPoint)
            {
                const bool useSecondary = line.useSecondaryAxes && secondaryAxesEnabled;
                p.setPen(QPen(QColor(line.color.red(), line.color.green(), line.color.blue(), 120), 1, Qt::DashLine));
                if (useSecondary)
                {
                    p.drawLine(QPointF(mappedPoint.x(), area.top()), mappedPoint);
                    p.drawLine(QPointF(area.right(), mappedPoint.y()), mappedPoint);
                }
                else
                {
                    p.drawLine(QPointF(mappedPoint.x(), area.bottom()), mappedPoint);
                    p.drawLine(QPointF(area.left(), mappedPoint.y()), mappedPoint);
                }

                p.setPen(QPen(QColor(90, 90, 90), 1));
                constexpr qreal kTick = 4.0;
                if (useSecondary)
                {
                    // Tick + value on top X axis.
                    p.drawLine(QPointF(mappedPoint.x(), area.top()), QPointF(mappedPoint.x(), area.top() - kTick));
                    p.drawText(QPointF(mappedPoint.x() - 12, area.top() - 6), QString::number(sourcePoint.x(), 'f', 2));
                    // Tick + value on right Y axis.
                    p.drawLine(QPointF(area.right(), mappedPoint.y()), QPointF(area.right() + kTick, mappedPoint.y()));
                    p.drawText(QPointF(area.right() + 10, mappedPoint.y() - 2), QString::number(sourcePoint.y(), 'f', 3));
                }
                else
                {
                    // Tick + value on bottom X axis.
                    p.drawLine(QPointF(mappedPoint.x(), area.bottom()), QPointF(mappedPoint.x(), area.bottom() + kTick));
                    p.drawText(QPointF(mappedPoint.x() - 12, area.bottom() + 14), QString::number(sourcePoint.x(), 'f', 2));
                    // Tick + value on left Y axis.
                    p.drawLine(QPointF(area.left(), mappedPoint.y()), QPointF(area.left() - kTick, mappedPoint.y()));
                    p.drawText(QPointF(area.left() - 38, mappedPoint.y() + 4), QString::number(sourcePoint.y(), 'f', 3));
                }
            }

            if (isMarkerPoint)
            {
                p.setPen(QPen(line.color, 1));
                p.drawEllipse(mappedPoint, 3.0, 3.0);
                if (showPointLabels)
                {
                    p.setPen(QPen(QColor(70, 70, 70), 1));
                    p.drawText(mappedPoint + QPointF(5.0, 12.0),
                               QString("(%1; %2)")
                                   .arg(sourcePoint.x(), 0, 'f', 3)
                                   .arg(sourcePoint.y(), 0, 'f', 3));
                    p.setPen(QPen(line.color, 1));
                }
            }
        }
    }
}

Chart::Chart(QWidget* parent)
    : QObject(parent)
{
    plot = new PlotWidget(parent);
    plot->setGeometry(parent->rect());
    plot->hide();

    parent->installEventFilter(this);
}

Chart::~Chart()
{
    plot = nullptr;
}

bool Chart::eventFilter(QObject* watched, QEvent* event)
{
    if (plot != nullptr && watched == plot->parent() && event->type() == QEvent::Resize)
    {
        auto* parentWidget = static_cast<QWidget*>(watched);
        plot->setGeometry(parentWidget->rect());
    }

    return QObject::eventFilter(watched, event);
}

void Chart::SetVisible(bool visible)
{
    plot->setVisible(visible);
}

void Chart::SetTitle(const QString title)
{
    plot->setWindowTitle(title);
}

void Chart::SetToolTip(const QString text)
{
    plot->setToolTip(text);
}

void Chart::SetAxesOnMax(bool enabled)
{
    if (plot != nullptr)
        plot->setAxesOnMax(enabled);
}

void Chart::SetAxisLabels(const QString& xLabel, const QString& yLabel)
{
    if (plot != nullptr)
        plot->setAxisLabels(xLabel, yLabel);
}

void Chart::SetShowPointLabels(bool enabled)
{
    if (plot != nullptr)
        plot->setShowPointLabels(enabled);
}

void Chart::SetSecondaryAxes(
    bool enabled,
    const QString& xLabel,
    const QString& yLabel,
    double xMin,
    double xMax,
    double yMin,
    double yMax)
{
    if (plot != nullptr)
        plot->setSecondaryAxes(enabled, xLabel, yLabel, xMin, xMax, yMin, yMax);
}

void Chart::AddLine(const points_arr& points)
{
    lines.push_back(points);
    plot->setLines(lines);
}

void Chart::Clear()
{
    lines.clear();
    plot->setLines(lines);
}

} // namespace app::core
