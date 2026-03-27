#ifndef APP_UI_TREND_TRENDINFOFORMATTER_H
#define APP_UI_TREND_TRENDINFOFORMATTER_H

#include <QDateTime>
#include <QString>

#include "app/ui/trend/trendtypes.h"

namespace app::ui::trend
{
class TrendInfoFormatter
{
public:
    static QString BuildMetricsQuickHelpHtml(const TrendDisplaySpec& displaySpec);
    static QString BuildRulerQuickHelpHtml(const TrendDisplaySpec& displaySpec);
    static QString BuildNavigationQuickHelpHtml();
    static QString BuildMetricBadgeHtml(const QString& text, bool highlighted);
    static QString BuildEmptyMetricBadgeHtml();
    static QString BuildMetricRowHtml(const TrendChannelSpec& channel,
                                      const QString& minValueHtml,
                                      const QString& maxValueHtml,
                                      const QString& avgValueHtml,
                                      const QString& rangeValueHtml,
                                      const QString& deltaValueHtml,
                                      const QString& rateValueHtml,
                                      const QString& stdValueHtml);
    static QString BuildStatsTableHtml(const QString& primaryRowHtml, const QString& secondaryRowHtml);
    static QString BuildEmptyStatsHtml(const TrendDisplaySpec& displaySpec, bool showSecondary);
    static QString BuildRulerHintHtml();
    static QString BuildRulerHtml(const QDateTime& timeA,
                                  double primaryValueA,
                                  double secondaryValueA,
                                  const QDateTime& timeB,
                                  double primaryValueB,
                                  double secondaryValueB,
                                  const TrendDisplaySpec& displaySpec,
                                  bool showSecondary);
    static QString BuildLegendHtml(const TrendDisplaySpec& displaySpec, bool showSecondary);
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDINFOFORMATTER_H
