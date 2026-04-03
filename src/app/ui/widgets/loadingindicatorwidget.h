#ifndef APP_UI_WIDGETS_LOADINGINDICATORWIDGET_H
#define APP_UI_WIDGETS_LOADINGINDICATORWIDGET_H

#include <QColor>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

namespace app::ui::widgets
{
class LoadingIndicatorWidget final : public QWidget
{
public:
    explicit LoadingIndicatorWidget(QWidget* parent = nullptr);

    void startSpinning();
    void showPixmap(const QPixmap& pixmap);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    enum class Mode
    {
        Spinner,
        Pixmap
    };

    QTimer timer_;
    int spinnerFrame_ = 0;
    Mode mode_ = Mode::Spinner;
    QPixmap pixmap_;
    QColor activeColor_ = QColor(54, 106, 179);
    QColor inactiveColor_ = QColor(209, 220, 235);
};
} // namespace app::ui::widgets

#endif // APP_UI_WIDGETS_LOADINGINDICATORWIDGET_H
