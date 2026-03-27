#ifndef TRENDPLOTWIDGET_H
#define TRENDPLOTWIDGET_H

#include <QOpenGLWidget>
#include <QString>
#include <QVector>

#include <functional>

#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{

class TrendPlotWidget : public QOpenGLWidget
{
public:
    static TrendPlotWidget* Create(QWidget* parent = nullptr);

    ~TrendPlotWidget() override = default;

    virtual void SetData(const QVector<TrendSample>& newSamples,
                         const QVector<TrendEventPoint>& newEventPoints,
                         const TrendDisplaySpec& displaySpec) = 0;
    virtual void SetStatsCallback(std::function<void(const QString&)> callback) = 0;
    virtual void SetRulerCallback(std::function<void(const QString&)> callback) = 0;
    virtual void SetSecondaryChannelVisible(bool enabled) = 0;
    virtual void SetExportCsvCallback(std::function<void()> callback) = 0;
    virtual void SetSecondaryChannelVisibilityChangedCallback(std::function<void(bool)> callback) = 0;

protected:
    explicit TrendPlotWidget(QWidget* parent = nullptr);
};

} // namespace app::ui::trend

#endif // TRENDPLOTWIDGET_H
