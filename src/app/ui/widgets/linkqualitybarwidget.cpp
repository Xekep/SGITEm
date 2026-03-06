#include "app/ui/widgets/linkqualitybarwidget.h"
#include <QPainter>
#include <QPalette>
#include <algorithm>

namespace app::ui::widgets
{
LinkQualityBarWidget::LinkQualityBarWidget(QWidget* parent)
    : QWidget(parent)
{
    setAutoFillBackground(false);
    setAttribute(Qt::WA_NoSystemBackground, false);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void LinkQualityBarWidget::setState(int level, int samples, bool active)
{
    const int boundedLevel = std::clamp(level, -1, 4);
    const int boundedSamples = std::max(0, samples);
    if (level_ == boundedLevel && samples_ == boundedSamples && active_ == active)
        return;
    level_ = boundedLevel;
    samples_ = boundedSamples;
    active_ = active;
    update();
}

void LinkQualityBarWidget::setRowBackgroundColor(const QColor& color)
{
    if (rowBackgroundColor_ == color)
        return;
    rowBackgroundColor_ = color;
    update();
}

void LinkQualityBarWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setPen(Qt::NoPen);
    if (rowBackgroundColor_.isValid())
        p.setBrush(rowBackgroundColor_);
    else
        p.setBrush(palette().brush(QPalette::Base));
    p.drawRect(rect());

    const QRectF content = rect().adjusted(4, 4, -4, -4);
    if (content.width() <= 4 || content.height() <= 4)
        return;

    const qreal radius = 5.0;
    p.setBrush(QColor(36, 36, 36));
    p.drawRoundedRect(content, radius, radius);

    constexpr int kSegments = 5;
    const qreal gap = 3.0;
    const qreal totalGap = gap * (kSegments - 1);
    const qreal segW = (content.width() - totalGap) / kSegments;
    const qreal segH = content.height() - 4.0;
    const qreal top = content.top() + 2.0;

    auto colorForSegment = [&](int segmentIndex) -> QColor {
        if (!active_ || samples_ <= 0 || level_ < 0)
            return QColor(78, 78, 78);
        if (segmentIndex > level_)
            return QColor(78, 78, 78);
        if (level_ == 0)
            return QColor(192, 57, 43);
        if (level_ == 1)
            return QColor(230, 126, 34);
        if (level_ == 2)
            return QColor(241, 196, 15);
        if (level_ == 3)
            return QColor(127, 186, 72);
        return QColor(39, 174, 96);
    };

    for (int i = 0; i < kSegments; ++i)
    {
        const qreal left = content.left() + i * (segW + gap);
        QRectF seg(left, top, segW, segH);
        p.setBrush(colorForSegment(i));
        p.drawRoundedRect(seg, 2.5, 2.5);
    }
}
} // namespace app::ui::widgets
