#include "app/ui/widgets/loadingindicatorwidget.h"

#include <QPainter>

namespace app::ui::widgets
{
LoadingIndicatorWidget::LoadingIndicatorWidget(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    timer_.setInterval(90);
    QObject::connect(&timer_, &QTimer::timeout, this, [this]() {
        spinnerFrame_ = (spinnerFrame_ + 1) % 12;
        update();
    });
    startSpinning();
}

void LoadingIndicatorWidget::startSpinning()
{
    mode_ = Mode::Spinner;
    pixmap_ = QPixmap();
    if (!timer_.isActive())
        timer_.start();
    update();
}

void LoadingIndicatorWidget::showPixmap(const QPixmap& pixmap)
{
    mode_ = Mode::Pixmap;
    pixmap_ = pixmap;
    timer_.stop();
    update();
}

void LoadingIndicatorWidget::paintEvent(QPaintEvent* event)
{
    QWidget::paintEvent(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (mode_ == Mode::Pixmap && !pixmap_.isNull())
    {
        const QSize targetSize = pixmap_.size().scaled(size(), Qt::KeepAspectRatio);
        const QRect targetRect(QPoint((width() - targetSize.width()) / 2, (height() - targetSize.height()) / 2), targetSize);
        painter.drawPixmap(targetRect, pixmap_);
        return;
    }

    const int segmentCount = 12;
    const qreal side = qMin(width(), height());
    const qreal outerRadius = side * 0.42;
    const qreal innerRadius = outerRadius * 0.55;
    const qreal segmentLength = outerRadius - innerRadius;
    const qreal segmentWidth = qMax<qreal>(2.0, side * 0.08);

    painter.translate(rect().center());

    for (int i = 0; i < segmentCount; ++i)
    {
        painter.save();
        painter.rotate((360.0 / segmentCount) * i);

        const int normalizedIndex = (i - spinnerFrame_ + segmentCount) % segmentCount;
        const qreal alpha = 1.0 - (static_cast<qreal>(normalizedIndex) / segmentCount) * 0.78;
        QColor color = normalizedIndex == 0 ? activeColor_ : inactiveColor_;
        color.setAlphaF(qBound(0.18, alpha, 1.0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(
            QRectF(-segmentWidth / 2.0, -outerRadius, segmentWidth, segmentLength),
            segmentWidth / 2.0,
            segmentWidth / 2.0);
        painter.restore();
    }
}
} // namespace app::ui::widgets
