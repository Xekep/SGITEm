#ifndef APP_UI_TREND_TRENDEVENTDETECTOR_H
#define APP_UI_TREND_TRENDEVENTDETECTOR_H

#include <cstdint>
#include <optional>

#include <QDateTime>
#include <QVector>

#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{
class TrendEventDetector
{
public:
    QVector<TrendEventPoint> Detect(uint16_t currentFlags, const QDateTime& now, double concentration);

private:
    std::optional<uint16_t> previousFlags_;
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDEVENTDETECTOR_H
