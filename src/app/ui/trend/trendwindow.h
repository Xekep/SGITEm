#ifndef TRENDWINDOW_H
#define TRENDWINDOW_H

#include <QDialog>
#include <QLabel>
#include <QString>
#include <QVector>

#include <memory>

#include "app/ui/trend/trendtypes.h"
#include "app/ui/trend/trendwindowadapter.h"

namespace app::ui::trend
{
class TrendPlotWidget;

class TrendWindow : public QDialog
{
    Q_OBJECT
public:
    TrendWindow(int deviceAddr, std::unique_ptr<TrendWindowAdapter> adapter, QWidget* parent = nullptr);
    ~TrendWindow() override;

    int DeviceAddr() const { return deviceAddr; }
    void AppendSample(const TrendInputSample& sample);
    void SetDeviceSerial(uint serial);

private:
    QString ExportCsvDefaultFileName() const;
    QString BuildWindowTitle() const;
    void UpdateLegend(bool showSecondaryChannel);
    void ExportToCsv();
    void SchedulePlotRefresh();
    void FlushPlotRefresh();

private:
    int deviceAddr = 0;
    uint deviceSerial = 0;
    TrendPlotWidget* plotWidget = nullptr;
    QLabel* legendLabel = nullptr;
    QLabel* rulerLabel = nullptr;
    QLabel* statsLabel = nullptr;
    QVector<TrendSample> samples;
    QVector<TrendEventPoint> eventPoints;
    std::unique_ptr<TrendWindowAdapter> adapter_;
    bool refreshScheduled = false;

    static constexpr int kPlotRefreshIntervalMs = 40;
};

} // namespace app::ui::trend

#endif // TRENDWINDOW_H
