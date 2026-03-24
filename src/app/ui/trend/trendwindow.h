#ifndef TRENDWINDOW_H
#define TRENDWINDOW_H

#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QString>
#include <QTimer>
#include <QVector>

#include <cstdint>

#include "app/ui/trend/trendeventdetector.h"
#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{
class TrendPlotWidget;

class TrendWindow : public QDialog
{
    Q_OBJECT
public:
    TrendWindow(int deviceAddr, int sensorType, QWidget* parent = nullptr);
    int DeviceAddr() const { return deviceAddr; }
    void AppendSample(double concentration, double voltage, int sensorType, uint16_t iFlags);
    void SetDeviceSerial(uint serial);

private:
    QString ExportCsvDefaultFileName() const;
    QString BuildWindowTitle() const;
    QString BuildLegendHtml(bool showVoltage) const;
    void UpdateLegend(bool showVoltage);
    void ExportToCsv();
    QString SensorUnits() const;
    void SchedulePlotRefresh();
    void FlushPlotRefresh();

private:
    int deviceAddr = 0;
    int sensorType = 0;
    uint deviceSerial = 0;
    TrendPlotWidget* plotWidget = nullptr;
    QLabel* legendLabel = nullptr;
    QLabel* rulerLabel = nullptr;
    QLabel* statsLabel = nullptr;
    QVector<TrendSample> samples;
    QVector<TrendEventPoint> eventPoints;
    TrendEventDetector eventDetector_;
    bool refreshScheduled = false;

    static constexpr int kPlotRefreshIntervalMs = 40;
};

} // namespace app::ui::trend

#endif // TRENDWINDOW_H
