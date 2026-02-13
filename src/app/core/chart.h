#ifndef CHART_H
#define CHART_H

#include <QColor>
#include <QPolygonF>
#include <QWidget>
#include <QObject>

namespace app::core
{
struct points_arr
{
    QPolygonF points;
    QColor color;
    QString name;
};

class PlotWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PlotWidget(QWidget* parent = nullptr);
    void setLines(const QList<points_arr>& lines);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<points_arr> lines;
};

class Chart : public QObject
{
    Q_OBJECT
public:
    Chart(QWidget* parent);
    ~Chart();
    void AddLine(const points_arr& points);
    void Clear();
    void SetTitle(const QString title);
    void SetToolTip(const QString text);
    void SetVisible(bool visible);

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    PlotWidget* plot = nullptr;
    QList<points_arr> lines;
};
} // namespace app::core

#endif // CHART_H
