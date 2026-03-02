#ifndef APP_CORE_LEDINDICATOR_H
#define APP_CORE_LEDINDICATOR_H

#include <QPainter>
#include <QProxyStyle>
#include <QWidget>

namespace app::core
{
class TooltipProxyStyle final : public QProxyStyle
{
public:
    using QProxyStyle::QProxyStyle;

    int styleHint(StyleHint hint,
                  const QStyleOption* option = nullptr,
                  const QWidget* widget = nullptr,
                  QStyleHintReturn* returnData = nullptr) const override
    {
        if (hint == QStyle::SH_ToolTip_WakeUpDelay)
            return 0;
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

class LedIndicator : public QWidget
{
    Q_OBJECT
public:
    explicit LedIndicator(QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedSize(28, 28);
        setStyle(new TooltipProxyStyle(style()));
        lit = false;
        onColor = Qt::green;
        offColor = Qt::red;
        onPattern = Qt::SolidPattern;
        offPattern = Qt::SolidPattern;
        ledSize = 20;
    }

    void setState(bool state)
    {
        lit = state;
        repaint();
    }

    void setOnColor(const QColor& color)
    {
        onColor = color;
        repaint();
    }

    void setOffColor(const QColor& color)
    {
        offColor = color;
        repaint();
    }

    void setLedSize(int size)
    {
        ledSize = size;
        setFixedSize(size + 10, size + 10);
        repaint();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const auto brush = lit ? QBrush(onColor, onPattern) : QBrush(offColor, offPattern);
        painter.setBrush(brush);
        painter.drawEllipse(0, 0, ledSize, ledSize);
    }

private:
    bool lit = false;
    QColor onColor;
    QColor offColor;
    Qt::BrushStyle onPattern = Qt::SolidPattern;
    Qt::BrushStyle offPattern = Qt::SolidPattern;
    int ledSize = 20;
};
} // namespace app::core

#endif // APP_CORE_LEDINDICATOR_H
