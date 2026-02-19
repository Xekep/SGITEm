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

void PlotWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area = rect().adjusted(42, 10, -12, -34);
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

    // Light grid for readability.
    p.setPen(QPen(QColor(225, 225, 225), 1, Qt::DashLine));
    for (int i = 1; i < 5; ++i)
    {
        const qreal x = area.left() + (area.width() * i) / 5.0;
        const qreal y = area.top() + (area.height() * i) / 5.0;
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }

    // Axes: draw zero axes when inside range, otherwise on frame edge.
    const qreal axisXValue = (minX <= 0.0 && maxX >= 0.0) ? 0.0 : minX;
    const qreal axisYValue = (minY <= 0.0 && maxY >= 0.0) ? 0.0 : minY;
    const qreal axisXPos = mapPoint(QPointF(axisXValue, minY)).x();
    const qreal axisYPos = mapPoint(QPointF(minX, axisYValue)).y();

    p.setPen(QPen(Qt::black, 1));
    p.drawLine(QPointF(axisXPos, area.top()), QPointF(axisXPos, area.bottom()));
    p.drawLine(QPointF(area.left(), axisYPos), QPointF(area.right(), axisYPos));

    p.setPen(Qt::black);
    p.drawText(QPointF(area.right() - 50, axisYPos - 4), "U, В");
    p.drawText(QPointF(axisXPos + 4, area.top() + 12), "C");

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

        // Mark calibration points.
        p.setPen(QPen(line.color, 1));
        p.setBrush(QBrush(line.color));
        for (int i = 0; i < poly.size(); ++i)
        {
            const QPointF& mappedPoint = poly.at(i);
            p.drawEllipse(mappedPoint, 3.0, 3.0);
            const QPointF& sourcePoint = line.points.at(i);
            p.setPen(QPen(QColor(70, 70, 70), 1));
            p.drawText(mappedPoint + QPointF(5.0, -5.0),
                       QString("(%1; %2)")
                           .arg(sourcePoint.x(), 0, 'f', 3)
                           .arg(sourcePoint.y(), 0, 'f', 3));
            p.setPen(QPen(line.color, 1));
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




