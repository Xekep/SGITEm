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

    const QRectF area = rect().adjusted(30, 10, -10, -30);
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

    for (const points_arr& line : lines)
    {
        if (line.points.size() < 2)
            continue;

        QPolygonF poly;
        for (const QPointF& pt : line.points)
            poly << mapPoint(pt);

        p.setPen(QPen(line.color, 2));
        p.drawPolyline(poly);
    }
}

Chart::Chart(QWidget* parent)
{
    plot = new PlotWidget(parent);
    plot->setGeometry(parent->rect());
    plot->hide();

    parent->installEventFilter(this);
}

Chart::~Chart()
{
    delete plot;
}

bool Chart::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == plot->parent() && event->type() == QEvent::Resize)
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




