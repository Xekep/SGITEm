#include "app/ui/trend/trendwindow.h"

#include <QColor>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

#include "domain/sgitemdata.h"

namespace app::ui::trend
{
class TrendWindow::PlotWidget : public QWidget
{
public:
    explicit PlotWidget(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setMouseTracking(true);
        setMinimumSize(640, 320);
    }

    void SetData(const QVector<TrendSample>& newSamples, const QVector<TrendEventPoint>& newEventPoints, const QString& units)
    {
        samples = newSamples;
        eventPoints = newEventPoints;
        yUnits = units;
        update();
    }

    void SetStatsCallback(std::function<void(const QString&)> callback)
    {
        statsCallback = std::move(callback);
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QWidget::paintEvent(event);

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(Qt::white));

        const QRectF plot = rect().adjusted(56, 20, -20, -40);
        plotArea = plot;
        p.setPen(QPen(QColor(220, 220, 220), 1));
        p.drawRect(plot);
        markerTooltipAnchors.clear();
        sampleTooltipAnchors.clear();

        if (samples.isEmpty())
        {
            p.setPen(QPen(QColor(Qt::darkGray)));
            p.drawText(plot, Qt::AlignCenter, QStringLiteral("Нет данных для тренда"));
            return;
        }

        qint64 minTime = samples.front().time.toMSecsSinceEpoch();
        qint64 maxTime = samples.back().time.toMSecsSinceEpoch();
        for (const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            minTime = std::min(minTime, t);
            maxTime = std::max(maxTime, t);
        }
        if (maxTime == minTime)
            maxTime = minTime + 1000;

        dataMinTime = minTime;
        dataMaxTime = maxTime;

        if (!viewInitialized)
        {
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - kMinWindowMs;
            viewInitialized = true;
            followLatest = true;
        }
        else if (followLatest)
        {
            qint64 window = viewMaxTime - viewMinTime;
            if (window < kMinWindowMs)
                window = kMinWindowMs;
            if (window > kMaxWindowMs)
                window = kMaxWindowMs;
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - window;
        }
        if (viewMaxTime > dataMaxTime)
        {
            const qint64 span = viewMaxTime - viewMinTime;
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - std::max<qint64>(kMinWindowMs, span);
        }
        if (viewMaxTime <= viewMinTime)
            viewMaxTime = viewMinTime + kMinWindowMs;

        double minY = 0.0;
        double maxY = 0.0;
        bool haveVisibleY = false;
        bool haveVisibleSamples = false;
        for (const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            if (t < viewMinTime || t > viewMaxTime)
                continue;
            haveVisibleSamples = true;
            if (!haveVisibleY)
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
        if (!haveVisibleSamples)
        {
            const qint64 window = std::max<qint64>(kMinWindowMs, viewMaxTime - viewMinTime);
            viewMaxTime = dataMaxTime;
            viewMinTime = viewMaxTime - std::min(window, kMaxWindowMs);
            followLatest = true;
            for (const auto& sample : samples)
            {
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if (t < viewMinTime || t > viewMaxTime)
                    continue;
                if (!haveVisibleY)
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
        if (!haveVisibleY)
        {
            minY = maxY = samples.back().concentration;
        }
        const double dataCenter = (minY + maxY) * 0.5;
        double targetSpan = std::max(0.02, (maxY - minY) * 1.15);
        if (std::abs(maxY - minY) < 1e-9)
            targetSpan = std::max(0.02, std::abs(dataCenter) * 0.03);

        if (!hasDisplayedYRange)
        {
            displayedMinY = dataCenter - targetSpan * 0.5;
            displayedMaxY = dataCenter + targetSpan * 0.5;
            hasDisplayedYRange = true;
        }
        else
        {
            double currentSpan = std::max(0.02, displayedMaxY - displayedMinY);
            double currentCenter = (displayedMinY + displayedMaxY) * 0.5;

            const double innerMargin = currentSpan * 0.12;
            const double innerMin = displayedMinY + innerMargin;
            const double innerMax = displayedMaxY - innerMargin;
            const bool needExpand = (minY < innerMin) || (maxY > innerMax);

            if (needExpand)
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
                currentSpan += (targetSpan - currentSpan) * 0.02;
                const double centerDeadband = currentSpan * 0.05;
                const double deltaCenter = dataCenter - currentCenter;
                if (std::abs(deltaCenter) > centerDeadband)
                    currentCenter += deltaCenter * 0.05;
            }

            displayedMinY = currentCenter - currentSpan * 0.5;
            displayedMaxY = currentCenter + currentSpan * 0.5;
        }
        minY = displayedMinY;
        maxY = displayedMaxY;

        auto toPoint = [&](qint64 tMs, double yValue) -> QPointF {
            const double x = plot.left() + (static_cast<double>(tMs - viewMinTime) / static_cast<double>(viewMaxTime - viewMinTime)) * plot.width();
            const double y = plot.bottom() - ((yValue - minY) / (maxY - minY)) * plot.height();
            return {x, y};
        };
        auto formatTimeInfo = [&](const QDateTime& ts) -> QString {
            const double fromStartSec = static_cast<double>(ts.toMSecsSinceEpoch() - dataMinTime) / 1000.0;
            return QStringLiteral("Время: %1\nОт старта: %2 с")
                .arg(ts.toString(QStringLiteral("dd.MM.yyyy HH:mm:ss")))
                .arg(fromStartSec, 0, 'f', 1);
        };

        p.setPen(QPen(QColor(80, 80, 80), 1));
        p.drawText(QRectF(4, plot.top() - 4, 48, 20), Qt::AlignRight | Qt::AlignVCenter, QString::number(maxY, 'f', 2));
        p.drawText(QRectF(4, plot.bottom() - 8, 48, 20), Qt::AlignRight | Qt::AlignVCenter, QString::number(minY, 'f', 2));
        p.drawText(QRectF(plot.left(), rect().bottom() - 20, plot.width(), 16), Qt::AlignCenter, QStringLiteral("Время"));
        p.drawText(QRectF(6, 2, 60, 16), Qt::AlignLeft, yUnits);

        const int sampleCount = static_cast<int>(samples.size());
        int firstIdx = -1;
        int lastIdx = -1;
        for (int i = 0; i < sampleCount; ++i)
        {
            const qint64 t = samples.at(i).time.toMSecsSinceEpoch();
            if (t >= viewMinTime && firstIdx == -1)
                firstIdx = i;
            if (t <= viewMaxTime)
                lastIdx = i;
        }
        if (firstIdx == -1)
        {
            if (sampleCount > 0 && samples.front().time.toMSecsSinceEpoch() > viewMaxTime)
            {
                firstIdx = 0;
                lastIdx = std::min(1, sampleCount - 1);
            }
            else if (sampleCount > 0)
            {
                firstIdx = std::max(0, sampleCount - 2);
                lastIdx = sampleCount - 1;
            }
        }
        else
        {
            firstIdx = std::max(0, firstIdx - 1);
            lastIdx = std::min(sampleCount - 1, lastIdx + 1);
        }

        QPainterPath path;
        bool hasFirst = false;
        for (int i = firstIdx; i >= 0 && i <= lastIdx; ++i)
        {
            const auto& sample = samples.at(i);
            const QPointF pt = toPoint(sample.time.toMSecsSinceEpoch(), sample.concentration);
            if (!hasFirst)
            {
                path.moveTo(pt);
                hasFirst = true;
            }
            else
            {
                path.lineTo(pt);
            }
        }
        p.save();
        p.setClipRect(plot.adjusted(1, 1, -1, -1));

        p.setPen(QPen(QColor(40, 120, 220), 2));
        p.drawPath(path);

        p.setPen(QPen(QColor(255, 255, 255), 1));
        p.setBrush(QColor(40, 120, 220));
        for (int i = firstIdx; i >= 0 && i <= lastIdx; ++i)
        {
            const auto& sample = samples.at(i);
            const qint64 t = sample.time.toMSecsSinceEpoch();
            if (t < viewMinTime || t > viewMaxTime)
                continue;
            const QPointF pt = toPoint(t, sample.concentration);
            p.drawEllipse(pt, 2.5, 2.5);
            if (plot.contains(pt))
            {
                sampleTooltipAnchors.push_back(
                    {pt, QStringLiteral("Концентрация: %1 %2\n%3")
                             .arg(sample.concentration, 0, 'f', 2)
                             .arg(yUnits)
                             .arg(formatTimeInfo(sample.time))});
            }
        }

        p.setPen(QPen(QColor(255, 255, 255), 1));
        p.setBrush(QColor(220, 40, 40));
        for (const auto& eventPoint : eventPoints)
        {
            const qint64 t = eventPoint.time.toMSecsSinceEpoch();
            if (t < viewMinTime || t > viewMaxTime)
                continue;
            const QPointF pt = toPoint(t, eventPoint.concentration);
            QPolygonF diamond;
            diamond << QPointF(pt.x(), pt.y() - 5.0)
                    << QPointF(pt.x() + 5.0, pt.y())
                    << QPointF(pt.x(), pt.y() + 5.0)
                    << QPointF(pt.x() - 5.0, pt.y());
            p.drawPolygon(diamond);
            if (plot.contains(pt))
            {
                markerTooltipAnchors.push_back(
                    {pt, QStringLiteral("Событие: %1\n%2")
                             .arg(eventPoint.text)
                             .arg(formatTimeInfo(eventPoint.time))});
            }
        }
        p.restore();

        p.setPen(QPen(QColor(80, 80, 80), 1));
        p.drawText(QRectF(plot.right() - 230, 2, 230, 16), Qt::AlignRight,
                   QStringLiteral("Синие точки: концентрация; красные ромбы: события"));

        const double leftSec = static_cast<double>(viewMinTime - dataMinTime) / 1000.0;
        const double rightSec = static_cast<double>(viewMaxTime - dataMinTime) / 1000.0;
        const QString modeText = followLatest ? QStringLiteral("LIVE") : QStringLiteral("HISTORY");
        p.drawText(QRectF(plot.left(), 2, plot.width() - 240, 16), Qt::AlignLeft,
                   QStringLiteral("%1  [%2 s .. %3 s]").arg(modeText)
                       .arg(leftSec, 0, 'f', 1)
                       .arg(rightSec, 0, 'f', 1));

        if (statsCallback)
        {
            double statsMin = std::numeric_limits<double>::max();
            double statsMax = std::numeric_limits<double>::lowest();
            double sum = 0.0;
            int count = 0;
            bool haveFirst = false;
            double firstValue = 0.0;
            double lastValue = 0.0;
            qint64 firstTime = 0;
            qint64 lastTime = 0;

            for (const auto& sample : samples)
            {
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if (t < viewMinTime || t > viewMaxTime)
                    continue;

                const double v = sample.concentration;
                statsMin = std::min(statsMin, v);
                statsMax = std::max(statsMax, v);
                sum += v;
                ++count;

                if (!haveFirst)
                {
                    haveFirst = true;
                    firstValue = v;
                    firstTime = t;
                }
                lastValue = v;
                lastTime = t;
            }

            if (count == 0)
            {
                statsCallback(QStringLiteral("Min: - | Max: - | Avg: - | dC: - | d/dt: -"));
            }
            else
            {
                const double avg = sum / static_cast<double>(count);
                QString deltaText = QStringLiteral("-");
                QString rateText = QStringLiteral("-");
                if (haveFirst && lastTime > firstTime)
                {
                    const double delta = lastValue - firstValue;
                    const double minutes = static_cast<double>(lastTime - firstTime) / 60000.0;
                    deltaText = QStringLiteral("%1 %2").arg(delta, 0, 'f', 3).arg(yUnits);
                    if (minutes > 1e-9)
                    {
                        const double slope = delta / minutes;
                        rateText = QStringLiteral("%1 %2/min").arg(slope, 0, 'f', 3).arg(yUnits);
                    }
                }

                statsCallback(
                    QStringLiteral("Min: %1 %2 | Max: %3 %4 | Avg: %5 %6 | dC: %7 | d/dt: %8")
                        .arg(statsMin, 0, 'f', 3).arg(yUnits)
                        .arg(statsMax, 0, 'f', 3).arg(yUnits)
                        .arg(avg, 0, 'f', 3).arg(yUnits)
                        .arg(deltaText)
                        .arg(rateText));
            }
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::MiddleButton)
        {
            followLatest = true;
            update();
            event->accept();
            return;
        }

        if (event->button() == Qt::LeftButton && plotArea.contains(event->position()))
        {
            dragging = true;
            lastDragPos = event->position();
            panRemainderMs = 0.0;
            followLatest = false;
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && dragging)
        {
            dragging = false;
            const qint64 span = std::max<qint64>(1, viewMaxTime - viewMinTime);
            const qint64 eps = std::max<qint64>(1000, span / 50);
            if ((dataMaxTime - viewMaxTime) <= eps)
                followLatest = true;
            unsetCursor();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (dragging && plotArea.width() > 1.0)
        {
            const double dx = event->position().x() - lastDragPos.x();
            const qint64 span = viewMaxTime - viewMinTime;
            if (span > 0)
            {
                const double msPerPixel = static_cast<double>(span) / plotArea.width();
                panRemainderMs += -dx * msPerPixel;
                const qint64 shift = static_cast<qint64>(std::llround(panRemainderMs));
                if (shift != 0)
                {
                    panRemainderMs -= static_cast<double>(shift);
                    viewMinTime += shift;
                    viewMaxTime += shift;
                    if (viewMinTime < dataMinTime)
                    {
                        const qint64 corr = dataMinTime - viewMinTime;
                        viewMinTime += corr;
                        viewMaxTime += corr;
                    }
                    if (viewMaxTime > dataMaxTime)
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
        const QPointF cursor = event->position();
        for (const auto& marker : markerTooltipAnchors)
        {
            const QPointF delta = marker.first - cursor;
            if (std::sqrt(delta.x() * delta.x() + delta.y() * delta.y()) <= radius)
            {
                QToolTip::showText(event->globalPosition().toPoint(), marker.second, this);
                return;
            }
        }
        for (const auto& sample : sampleTooltipAnchors)
        {
            const QPointF delta = sample.first - cursor;
            if (std::sqrt(delta.x() * delta.x() + delta.y() * delta.y()) <= radius)
            {
                QToolTip::showText(event->globalPosition().toPoint(), sample.second, this);
                return;
            }
        }
        QToolTip::hideText();
        QWidget::mouseMoveEvent(event);
    }

    void wheelEvent(QWheelEvent* event) override
    {
        if (!plotArea.contains(event->position()) || !viewInitialized)
        {
            QWidget::wheelEvent(event);
            return;
        }

        const qint64 span = viewMaxTime - viewMinTime;
        if (span <= 0)
        {
            QWidget::wheelEvent(event);
            return;
        }

        const double steps = static_cast<double>(event->angleDelta().y()) / 120.0;
        if (std::abs(steps) < 1e-9)
        {
            QWidget::wheelEvent(event);
            return;
        }

        qint64 secondsPerStep = 1;
        const auto mods = event->modifiers();
        if ((mods & Qt::ControlModifier) && (mods & Qt::ShiftModifier))
            secondsPerStep = 30;
        else if (mods & Qt::ShiftModifier)
            secondsPerStep = 10;
        else if (mods & Qt::ControlModifier)
            secondsPerStep = 5;

        const qint64 deltaSpan = static_cast<qint64>(std::llround(steps * 1000.0 * static_cast<double>(secondsPerStep)));
        qint64 newSpan = span - deltaSpan;
        newSpan = std::clamp(newSpan, kMinWindowMs, kMaxWindowMs);

        const double ratioRaw = (event->position().x() - plotArea.left()) / plotArea.width();
        const double ratio = std::clamp(ratioRaw, 0.0, 1.0);
        const qint64 anchor = viewMinTime + static_cast<qint64>(std::llround(static_cast<double>(span) * ratio));

        qint64 newMin = anchor - static_cast<qint64>(std::llround(static_cast<double>(newSpan) * ratio));
        qint64 newMax = newMin + newSpan;
        if (newMax > dataMaxTime)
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

private:
    QVector<TrendSample> samples;
    QVector<TrendEventPoint> eventPoints;
    QString yUnits;
    QVector<QPair<QPointF, QString>> markerTooltipAnchors;
    QVector<QPair<QPointF, QString>> sampleTooltipAnchors;
    QRectF plotArea;
    qint64 dataMinTime = 0;
    qint64 dataMaxTime = 0;
    qint64 viewMinTime = 0;
    qint64 viewMaxTime = 0;
    bool viewInitialized = false;
    bool followLatest = true;
    bool dragging = false;
    QPointF lastDragPos;
    double panRemainderMs = 0.0;
    bool hasDisplayedYRange = false;
    double displayedMinY = 0.0;
    double displayedMaxY = 1.0;
    std::function<void(const QString&)> statsCallback;

    static constexpr qint64 kMinWindowMs = 30 * 1000;
    static constexpr qint64 kMaxWindowMs = 60 * 60 * 1000;
};

TrendWindow::TrendWindow(int deviceAddr, int sensorType, QWidget* parent)
    : QDialog(parent)
    , deviceAddr(deviceAddr)
    , sensorType(sensorType)
{
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowFlag(Qt::WindowMaximizeButtonHint, true);
    setWindowFlag(Qt::WindowMinimizeButtonHint, true);
    setWindowTitle(QStringLiteral("Тренд датчика #%1").arg(deviceAddr));
    resize(900, 460);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    auto* hint = new QLabel(QStringLiteral("Данные хранятся только в памяти до закрытия этого окна."), this);
    hint->setStyleSheet(QStringLiteral("color: #5a5a5a;"));
    rootLayout->addWidget(hint);

    statsLabel = new QLabel(QStringLiteral("Min: - | Max: - | Avg: - | dC: - | d/dt: -"), this);
    statsLabel->setStyleSheet(QStringLiteral("color: #404040;"));
    rootLayout->addWidget(statsLabel);

    plotWidget = new PlotWidget(this);
    plotWidget->SetStatsCallback([this](const QString& text) {
        if (statsLabel != nullptr)
            statsLabel->setText(text);
    });
    rootLayout->addWidget(plotWidget, 1);
}

void TrendWindow::AppendSample(double concentration, int newSensorType, uint16_t iFlags)
{
    sensorType = newSensorType;
    const auto now = QDateTime::currentDateTime();
    samples.push_back({now, concentration});

    const QStringList events = DetectEvents(iFlags);
    for (const auto& eventText : events)
        eventPoints.push_back({now, concentration, eventText});

    constexpr int maxSamples = 10000;
    constexpr int maxEvents = 3000;
    if (samples.size() > maxSamples)
        samples.remove(0, samples.size() - maxSamples);
    if (eventPoints.size() > maxEvents)
        eventPoints.remove(0, eventPoints.size() - maxEvents);

    plotWidget->SetData(samples, eventPoints, SensorUnits());
}

QString TrendWindow::SensorUnits() const
{
    if (sensorType == FLAG_CO_TYPE)
        return QStringLiteral("ppm");
    return QStringLiteral("об.%");
}

QStringList TrendWindow::DetectEvents(uint16_t currentFlags)
{
    QStringList events;
    if (!previousFlags.has_value())
    {
        previousFlags = currentFlags;
        return events;
    }

    const uint16_t prev = previousFlags.value();
    if (prev == currentFlags)
        return events;

    const domain::SgitemData::_iFlags prevFlags = domain::SgitemData::_iFlags::fromUINT16(prev);
    const domain::SgitemData::_iFlags flags = domain::SgitemData::_iFlags::fromUINT16(currentFlags);

    if (!prevFlags.Overlaod && flags.Overlaod)
        events << QStringLiteral("Перегрузка");
    if (!prevFlags.Thresold2 && flags.Thresold2)
        events << QStringLiteral("Порог II");
    if (!prevFlags.Thresold1 && flags.Thresold1)
        events << QStringLiteral("Порог I");
    if (!prevFlags.TempThresold2 && flags.TempThresold2)
        events << QStringLiteral("Темп. порог II");
    if (!prevFlags.TempThresold1 && flags.TempThresold1)
        events << QStringLiteral("Темп. порог I");
    if (!prevFlags.SensorBroken && flags.SensorBroken)
        events << QStringLiteral("Обрыв сенсора");
    if (!prevFlags.EndOfLife && flags.EndOfLife)
        events << QStringLiteral("Конец срока службы");

    previousFlags = currentFlags;
    return events;
}
} // namespace app::ui::trend

