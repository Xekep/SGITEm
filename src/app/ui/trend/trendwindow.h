#ifndef TRENDWINDOW_H
#define TRENDWINDOW_H

#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace app::ui::trend
{
struct TrendSample
{
    QDateTime time;
    double concentration = 0.0;
};

struct TrendEventPoint
{
    QDateTime time;
    double concentration = 0.0;
    QString text;
};

class TrendWindow : public QDialog
{
    Q_OBJECT
public:
    explicit TrendWindow(int deviceAddr, int sensorType, QWidget* parent = nullptr);

    int DeviceAddr() const { return deviceAddr; }
    void AppendSample(double concentration, int sensorType, uint16_t iFlags);

private:
    QString SensorUnits() const;
    QStringList DetectEvents(uint16_t currentFlags);

    class PlotWidget;
    int deviceAddr = 0;
    int sensorType = 0;
    PlotWidget* plotWidget = nullptr;
    QLabel* statsLabel = nullptr;
    QVector<TrendSample> samples;
    QVector<TrendEventPoint> eventPoints;
    std::optional<uint16_t> previousFlags;
};
} // namespace app::ui::trend

#endif // TRENDWINDOW_H
