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
    QPolygonF valuePoints;
    QColor color;
    QString name;
    int markerOffset = 0;
    int markerCount = -1;
    bool useSecondaryAxes = false;
};

class PlotWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PlotWidget(QWidget* parent = nullptr);
    void setLines(const QList<points_arr>& lines);
    void setAxesOnMax(bool enabled);
    void setAxisLabels(const QString& xLabel, const QString& yLabel);
    void setShowPointLabels(bool enabled);
    void setSecondaryAxes(
        bool enabled,
        const QString& xLabel,
        const QString& yLabel,
        double xMin,
        double xMax,
        double yMin,
        double yMax);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<points_arr> lines;
    bool axesOnMax = false;
    bool showPointLabels = true;
    QString axisXLabel = "U, В";
    QString axisYLabel = "C";
    bool secondaryAxesEnabled = false;
    QString secondaryXLabel = "T, °C";
    QString secondaryYLabel = "K";
    double secondaryXMin = 0.0;
    double secondaryXMax = 1.0;
    double secondaryYMin = 0.0;
    double secondaryYMax = 1.0;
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
    void SetAxesOnMax(bool enabled);
    void SetAxisLabels(const QString& xLabel, const QString& yLabel);
    void SetShowPointLabels(bool enabled);
    void SetSecondaryAxes(
        bool enabled,
        const QString& xLabel,
        const QString& yLabel,
        double xMin,
        double xMax,
        double yMin,
        double yMax);

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    PlotWidget* plot = nullptr;
    QList<points_arr> lines;
};
} // namespace app::core

#endif // CHART_H
