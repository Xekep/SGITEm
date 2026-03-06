#ifndef LINKQUALITYBARWIDGET_H
#define LINKQUALITYBARWIDGET_H

#include <QWidget>

namespace app::ui::widgets
{
class LinkQualityBarWidget final : public QWidget
{
public:
    explicit LinkQualityBarWidget(QWidget* parent = nullptr);
    void setState(int level, int samples, bool active);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    int level_ = -1;
    int samples_ = 0;
    bool active_ = false;
};
} // namespace app::ui::widgets

#endif // LINKQUALITYBARWIDGET_H
