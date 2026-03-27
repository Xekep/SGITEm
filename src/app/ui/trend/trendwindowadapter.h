#ifndef APP_UI_TREND_TRENDWINDOWADAPTER_H
#define APP_UI_TREND_TRENDWINDOWADAPTER_H

#include <QDateTime>
#include <QString>
#include <QVector>

#include <cstdint>

#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{
struct TrendInputSample
{
    QDateTime time;
    double primaryValue = 0.0;
    double secondaryValue = 0.0;
    int sampleKind = 0;
    uint16_t stateFlags = 0;
};

class TrendWindowAdapter
{
public:
    virtual ~TrendWindowAdapter() = default;

    virtual TrendDisplaySpec DisplaySpec() const = 0;
    virtual QString BuildWindowTitle(int deviceAddr, uint deviceSerial) const = 0;
    virtual QString ExportDefaultFileName(int deviceAddr, uint deviceSerial) const = 0;
    virtual bool ExportSamples(const QVector<TrendSample>& samples, const QString& filePath) const = 0;
    virtual void AppendEvents(QVector<TrendEventPoint>& events, const TrendInputSample& sample) = 0;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDWINDOWADAPTER_H
