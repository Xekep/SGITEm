#include "app/ui/trend/trendplotwidget.h"

#include <QContextMenuEvent>
#include <QDateTime>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>
#include "app/core/utf8text.h"
#include <optional>

#include "app/ui/trend/trendplotrenderer.h"
#include "app/ui/trend/trendruler.h"
#include "app/ui/trend/trendstatistics.h"
#include "app/ui/trend/trendviewport.h"

namespace app::ui::trend
{

class TrendPlotWidgetImpl final : public TrendPlotWidget
{
public:
    explicit TrendPlotWidgetImpl(QWidget* parent = nullptr)
        : TrendPlotWidget(parent)
    {
        setMouseTracking(true);
        setMinimumSize(640, 320);
        setAutoFillBackground(false);
        setUpdateBehavior(QOpenGLWidget::PartialUpdate);
    }

    void SetData(const QVector<TrendSample>& newSamples,
                 const QVector<TrendEventPoint>& newEventPoints,
                 const TrendDisplaySpec& newDisplaySpec)
    {
        samplesPtr = &newSamples;
        eventPointsPtr = &newEventPoints;
        displaySpec = newDisplaySpec;
        if (newSamples.isEmpty())
        {
            SetHoveredPlotCursorPos(std::nullopt);
            SetHoveredSecondary(std::nullopt);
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

    void SetSecondaryChannelVisible(bool enabled)
    {
        showSecondaryChannel = enabled;
        UpdateRulerReadout();
        update();
    }

    void SetExportCsvCallback(std::function<void()> callback)
    {
        exportCsvCallback = std::move(callback);
    }

    void SetSecondaryChannelVisibilityChangedCallback(std::function<void(bool)> callback)
    {
        secondaryChannelVisibilityChangedCallback = std::move(callback);
    }

private:
    struct DataRefs
    {
        const QVector<TrendSample>& samples;
        const QVector<TrendEventPoint>& eventPoints;
    };

    QRectF SecondaryChannelToggleRect() const
    {
        return TrendSecondaryToggleArea(rect(), plotArea);
    }

    QString SecondaryChannelToggleTooltip() const
    {
        return showSecondaryChannel
            ? app::core::utf8::u8s(u8"Двойной щелчок: скрыть дополнительный канал")
            : app::core::utf8::u8s(u8"Двойной щелчок: показать дополнительный канал");
    }

protected:
    void paintGL() override
    {
        plotArea = TrendPlotArea(rect(), showSecondaryChannel);
        const auto data = ResolveDataRefs();
        if (!data.samples.isEmpty())
        {
            viewport.UpdateDataBounds(data.samples);
            ComputeDisplayedYRange(data.samples);
        }
        if (data.samples.isEmpty() || !showSecondaryChannel)
            hoveredSecondary.reset();

        const TrendPlotView view{
            rect(), PlotCoordinates(), viewport.DataStartMs(),
            viewport.IsFollowingLatest(), showSecondaryChannel
        };
        const TrendPlotHover hover{hoveredPlotCursorPos, hoveredSecondary};
        QPainter painter(this);
        hitTargets = DrawTrendPlot(painter, view, data.samples, data.eventPoints, displaySpec, ruler, hover);

        if (statsCallback && !data.samples.isEmpty())
            statsCallback(statistics.BuildHtml(data.samples, view.coordinates.time, displaySpec,
                                               showSecondaryChannel, QDateTime::currentMSecsSinceEpoch()));
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if(event->button() == Qt::MiddleButton)
        {
            // Quick jump to latest window.
            viewport.FollowLatest();
            update();
            event->accept();
            return;
        }

        if(event->button() == Qt::LeftButton && plotArea.contains(event->position()))
        {
            const std::optional<TrendRuler::Handle> handle = ruler.HitTest(event->position(), PlotCoordinates());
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
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && activeRulerHandle.has_value())
        {
            activeRulerHandle.reset();
            unsetCursor();
            event->accept();
            return;
        }

        if(event->button() == Qt::LeftButton && leftPressActive && !dragging)
        {
            leftPressActive = false;
            if(plotArea.contains(event->position()))
            {
                const std::optional<TrendRulerPoint> point = PickRulerPoint(event->position());
                if (point.has_value())
                {
                    ruler.PlaceNearest(*point);
                    RulerChanged();
                }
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
        const QPointF cursor = event->position();
        if (plotArea.contains(cursor) && !dragging)
            SetHoveredPlotCursorPos(cursor);
        else if (!activeRulerHandle.has_value())
            SetHoveredPlotCursorPos(std::nullopt);

        if (activeRulerHandle.has_value())
        {
            const std::optional<TrendRulerPoint> point = PickRulerPoint(event->position());
            if (point.has_value())
            {
                SetHoveredPlotCursorPos(event->position());
                ruler.Place(*activeRulerHandle, *point);
                RulerChanged();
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
                viewport.BeginPan();
                setCursor(Qt::ClosedHandCursor);
                QToolTip::hideText();
                SetHoveredSecondary(std::nullopt);
                SetHoveredPlotCursorPos(std::nullopt);
            }
        }

        if(dragging && plotArea.width() > 1.0)
        {
            viewport.Pan(event->position().x() - lastDragPos.x(), plotArea.width());
            lastDragPos = event->position();
            update();
            event->accept();
            return;
        }

        constexpr double radius = 8.0;
        constexpr double radiusSquared = radius * radius;
        if (ruler.HitTest(cursor, PlotCoordinates()).has_value())
        {
            SetHoveredSecondary(std::nullopt);
            if (!dragging)
                setCursor(Qt::SizeHorCursor);
            QToolTip::hideText();
            return;
        }
        for(const auto& marker : hitTargets.eventMarkers)
        {
            const QPointF delta = marker.first - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                SetHoveredSecondary(std::nullopt);
                QToolTip::showText(event->globalPosition().toPoint(), marker.second, this);
                return;
            }
        }
        for(const auto& sample : hitTargets.primaryMarkers)
        {
            const QPointF delta = sample.first - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                SetHoveredSecondary(std::nullopt);
                QToolTip::showText(event->globalPosition().toPoint(), sample.second, this);
                return;
            }
        }
        for(const auto& sample : hitTargets.secondaryMarkers)
        {
            const QPointF delta = sample.point - cursor;
            const double distSquared = delta.x() * delta.x() + delta.y() * delta.y();
            if(distSquared <= radiusSquared)
            {
                SetHoveredSecondary(sample);
                QToolTip::hideText();
                return;
            }
        }
        if(SecondaryChannelToggleRect().contains(cursor))
        {
            SetHoveredSecondary(std::nullopt);
            if(!dragging)
                setCursor(Qt::PointingHandCursor);
            QToolTip::showText(event->globalPosition().toPoint(), SecondaryChannelToggleTooltip(), this);
            return;
        }
        if(!dragging && (QWidget::cursor().shape() == Qt::PointingHandCursor || QWidget::cursor().shape() == Qt::SizeHorCursor))
            unsetCursor();
        SetHoveredSecondary(std::nullopt);
        QToolTip::hideText();
        QWidget::mouseMoveEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        SetHoveredPlotCursorPos(std::nullopt);
        SetHoveredSecondary(std::nullopt);
        QToolTip::hideText();
        QWidget::leaveEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        if(event->button() == Qt::LeftButton && SecondaryChannelToggleRect().contains(event->position()))
        {
            SetSecondaryChannelVisible(!showSecondaryChannel);
            if(secondaryChannelVisibilityChangedCallback)
                secondaryChannelVisibilityChangedCallback(showSecondaryChannel);
            unsetCursor();
            QToolTip::showText(event->globalPosition().toPoint(), SecondaryChannelToggleTooltip(), this);
            event->accept();
            return;
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    void wheelEvent(QWheelEvent* event) override
    {
        if(!plotArea.contains(event->position()) || !viewport.IsInitialized())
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
        const double ratio = (event->position().x() - plotArea.left()) / plotArea.width();
        viewport.Zoom(deltaSpan, ratio);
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
        const std::optional<TrendRulerPoint> clickedPoint =
            plotArea.contains(event->pos()) ? PickRulerPoint(event->pos()) : std::nullopt;
        QAction* setAAction = nullptr;
        QAction* setBAction = nullptr;
        QAction* clearRulerAction = nullptr;
        bool hasRulerActions = false;
        if (clickedPoint.has_value())
        {
            setAAction = menu.addAction(app::core::utf8::u8s(u8"Поставить A здесь"));
            setBAction = menu.addAction(app::core::utf8::u8s(u8"Поставить B здесь"));
            hasRulerActions = true;
        }
        if (ruler.HasPoints())
        {
            clearRulerAction = menu.addAction(app::core::utf8::u8s(u8"Сбросить A/B"));
            hasRulerActions = true;
        }
        if (hasRulerActions)
            menu.addSeparator();
        QAction* exportAction = menu.addAction(app::core::utf8::u8s(u8"Экспорт в CSV"));
        QAction* selected = menu.exec(event->globalPos());
        if (clickedPoint && (selected == setAAction || selected == setBAction))
        {
            ruler.Place(selected == setAAction ? TrendRuler::Handle::A : TrendRuler::Handle::B, *clickedPoint);
            RulerChanged();
        }
        else if (clearRulerAction && selected == clearRulerAction)
        {
            ruler.Clear();
            RulerChanged();
        }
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

    void SetHoveredSecondary(std::optional<TrendSecondaryAnchor> sample)
    {
        const bool changed =
            (hoveredSecondary.has_value() != sample.has_value()) ||
            (hoveredSecondary && sample &&
             (std::abs(hoveredSecondary->point.x() - sample->point.x()) > 0.5 ||
              std::abs(hoveredSecondary->point.y() - sample->point.y()) > 0.5 ||
              std::abs(hoveredSecondary->value - sample->value) > 1e-6));
        hoveredSecondary = std::move(sample);
        if (changed)
            update();
    }

    std::optional<TrendRulerPoint> PickRulerPoint(const QPointF& cursor) const
    {
        return TrendRuler::PickPoint(ResolveDataRefs().samples, hitTargets.primarySeries, hitTargets.secondarySeries,
                                    plotArea, viewport.VisibleRange(), cursor);
    }

    TrendPlotCoordinates PlotCoordinates() const
    {
        return {plotArea, viewport.VisibleRange(), displayedMinY, displayedMaxY};
    }

    void RulerChanged()
    {
        UpdateRulerReadout();
        update();
    }

    void UpdateRulerReadout()
    {
        if (rulerCallback)
            rulerCallback(ruler.Readout(displaySpec, showSecondaryChannel));
    }

    DataRefs ResolveDataRefs() const
    {
        static const QVector<TrendSample> kEmptySamples;
        static const QVector<TrendEventPoint> kEmptyEventPoints;
        return {(samplesPtr != nullptr) ? *samplesPtr : kEmptySamples,
                (eventPointsPtr != nullptr) ? *eventPointsPtr : kEmptyEventPoints};
    }

    void ComputeDisplayedYRange(const QVector<TrendSample>& samples)
    {
        double minY = 0.0;
        double maxY = 0.0;
        bool haveVisibleY = false;
        TrendTimeRange timeRange = viewport.VisibleRange();
        for(const auto& sample : samples)
        {
            const qint64 t = sample.time.toMSecsSinceEpoch();
            if(t < timeRange.startMs || t > timeRange.endMs)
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
        if (!haveVisibleY)
        {
            // If viewport went out of available history (for example after trimming),
            // snap back to the latest data window.
            viewport.RestoreLatestWindow();
            timeRange = viewport.VisibleRange();
            for(const auto& sample : samples)
            {
                const qint64 t = sample.time.toMSecsSinceEpoch();
                if(t < timeRange.startMs || t > timeRange.endMs)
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
    }

    const QVector<TrendSample>* samplesPtr = nullptr;
    const QVector<TrendEventPoint>* eventPointsPtr = nullptr;
    TrendDisplaySpec displaySpec{
        TrendChannelSpec{QStringLiteral("C"), QString()},
        TrendChannelSpec{QStringLiteral("U"), QStringLiteral("V")}
    };
    TrendPlotHitTargets hitTargets;
    std::optional<QPointF> hoveredPlotCursorPos;
    std::optional<TrendSecondaryAnchor> hoveredSecondary;
    QRectF plotArea;
    TrendViewport viewport;
    bool dragging = false;
    bool leftPressActive = false;
    std::optional<TrendRuler::Handle> activeRulerHandle;
    QPointF leftPressPos;
    QPointF lastDragPos;
    bool hasDisplayedYRange = false;
    double displayedMinY = 0.0;
    double displayedMaxY = 1.0;
    bool showSecondaryChannel = false;
    TrendRuler ruler;
    TrendStatistics statistics;
    std::function<void(const QString&)> statsCallback;
    std::function<void(const QString&)> rulerCallback;
    std::function<void()> exportCsvCallback;
    std::function<void(bool)> secondaryChannelVisibilityChangedCallback;

    static constexpr qreal kDragStartDistancePx = 5.0;
};

TrendPlotWidget::TrendPlotWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
}

TrendPlotWidget* TrendPlotWidget::Create(QWidget* parent)
{
    return new TrendPlotWidgetImpl(parent);
}

} // namespace app::ui::trend


