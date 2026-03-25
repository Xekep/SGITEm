#ifndef APP_UI_TREND_TRENDINFOFORMATTER_H
#define APP_UI_TREND_TRENDINFOFORMATTER_H

#include <QDateTime>
#include <QString>

namespace app::ui::trend
{
class TrendInfoFormatter
{
public:
    static QString BuildMetricsQuickHelpHtml(const QString& concentrationUnits);
    static QString BuildRulerQuickHelpHtml(const QString& concentrationUnits);
    static QString BuildNavigationQuickHelpHtml();
    static QString BuildMetricBadgeHtml(const QString& text, bool highlighted);
    static QString BuildEmptyMetricBadgeHtml();
    static QString BuildMetricRowHtml(const QString& label,
                                      const QString& units,
                                      const QString& minValueHtml,
                                      const QString& maxValueHtml,
                                      const QString& avgValueHtml,
                                      const QString& rangeValueHtml,
                                      const QString& deltaValueHtml,
                                      const QString& rateValueHtml,
                                      const QString& stdValueHtml);
    static QString BuildStatsTableHtml(const QString& concentrationRowHtml, const QString& voltageRowHtml);
    static QString BuildEmptyStatsHtml(const QString& concentrationUnits, bool showVoltage);
    static QString BuildRulerHintHtml();
    static QString BuildRulerHtml(const QDateTime& timeA,
                                  double concentrationA,
                                  double voltageA,
                                  const QDateTime& timeB,
                                  double concentrationB,
                                  double voltageB,
                                  const QString& concentrationUnits,
                                  bool showVoltage);
    static QString BuildLegendHtml(bool showVoltage);
};
} // namespace app::ui::trend

#endif // APP_UI_TREND_TRENDINFOFORMATTER_H
