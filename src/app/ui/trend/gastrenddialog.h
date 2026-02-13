#ifndef GASTRENDDIALOG_H
#define GASTRENDDIALOG_H

#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

#include "app/core/devices.h"

namespace App::Ui {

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

class TrendPlotWidget;

class GasTrendDialog : public QDialog
{
public:
    GasTrendDialog(uint concentratorNetAddr, uint detectorNetAddr, int sensorType, QWidget* parent = nullptr);
    void AppendDetectorState(const App::Core::GasDetector& detector);

private:
    QString SensorUnits() const;
    QStringList DetectEvents(const App::Core::GasDetector& current);

private:
    uint concentratorNetAddr = 0;
    uint detectorNetAddr = 0;
    int sensorType = 0;
    TrendPlotWidget* plotWidget = nullptr;
    QLabel* statsLabel = nullptr;
    QVector<TrendSample> samples;
    QVector<TrendEventPoint> eventPoints;
    std::optional<App::Core::GasDetector> previousState;
};

} // namespace App::Ui

#endif // GASTRENDDIALOG_H


