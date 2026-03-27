#ifndef APP_UI_TREND_SGITEMTRENDWINDOWADAPTER_H
#define APP_UI_TREND_SGITEMTRENDWINDOWADAPTER_H

#include "app/ui/trend/trendeventdetector.h"
#include "app/ui/trend/trendwindowadapter.h"

namespace app::ui::trend
{
class SgitemTrendWindowAdapter final : public TrendWindowAdapter
{
public:
    explicit SgitemTrendWindowAdapter(int sensorType);

    TrendDisplaySpec DisplaySpec() const override;
    QString BuildWindowTitle(int deviceAddr, uint deviceSerial) const override;
    QString ExportDefaultFileName(int deviceAddr, uint deviceSerial) const override;
    bool ExportSamples(const QVector<TrendSample>& samples, const QString& filePath) const override;
    void AppendEvents(QVector<TrendEventPoint>& events, const TrendInputSample& sample) override;

private:
    int sensorType_ = 0;
    TrendEventDetector eventDetector_;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_SGITEMTRENDWINDOWADAPTER_H
