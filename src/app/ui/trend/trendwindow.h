#ifndef TRENDWINDOW_H
#define TRENDWINDOW_H

#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QString>
#include <QTimer>
#include <QVector>

#include <cstdint>
#include <optional>

namespace app::ui::trend
{

struct TrendSample
{
    QDateTime time;
    double concentration = 0.0;
    double voltage = 0.0;
};

enum class TrendEventCategory
{
    General = 0,
    GasThreshold,
    TemperatureThreshold,
    ValveState,
    Communication,
    Service,
    Sensor
};

struct TrendEventPoint
{
    QDateTime time;
    double concentration = 0.0;
    QString text;
    int thresholdLevel = 0;
    TrendEventCategory category = TrendEventCategory::General;
};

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
    QVector<TrendEventPoint> DetectEvents(uint16_t currentFlags, const QDateTime& now, double concentration);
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
    std::optional<uint16_t> previousFlags;
    bool refreshScheduled = false;

    static constexpr int kPlotRefreshIntervalMs = 40;
};

} // namespace app::ui::trend

#endif // TRENDWINDOW_H
