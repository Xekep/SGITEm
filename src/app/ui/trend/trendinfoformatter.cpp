#include "app/ui/trend/trendinfoformatter.h"

#include <QCoreApplication>

#include <cmath>
#include <cstdlib>

namespace app::ui::trend
{
namespace
{
QString trTrendInfo(const char* sourceText)
{
    return QCoreApplication::translate("TrendWindow", sourceText);
}

QString MetricBadgeStyle(bool highlighted)
{
    if(highlighted)
        return "display:inline-block; min-width:112px; padding:3px 8px; border-radius:5px; "
               "background:#ffe7a3; color:#7a4b00; border:1px solid #e1b12c; font-weight:600;";
    return "display:inline-block; min-width:112px; padding:3px 8px; border-radius:5px; "
           "background:#f7f7f7; color:#202020; border:1px solid #e5e7eb;";
}

QString MetricCellHtml(const QString& title, const QString& valueHtml)
{
    return QString(
        "<td width='132' style='padding:2px 6px 4px 6px; vertical-align:top;'>"
        "<div style='font-size:11px; color:#6b7280; margin-bottom:2px;'>%1</div>"
        "%2"
        "</td>")
        .arg(title.toHtmlEscaped(), valueHtml);
}

QString MetricRowHeaderHtml(const QString& label, const QString& units)
{
    return QString(
        "<td width='74' style='padding:2px 6px 4px 0; vertical-align:top;'>"
        "<div style='font-weight:700; color:#1f2937;'>%1</div>"
        "<div style='font-size:11px; color:#6b7280;'>%2</div>"
        "</td>")
        .arg(label.toHtmlEscaped(), units.toHtmlEscaped());
}

struct MetricRowTitles
{
    QString min;
    QString max;
    QString avg;
    QString range;
    QString drift;
    QString driftRate;
    QString stddev;
};

MetricRowTitles BuildMetricRowTitles(const QString& label)
{
    if (label == "U")
    {
        return MetricRowTitles{
            "Umin",
            "Umax",
            "Uavg",
            "rU",
            "ΔU",
            "ΔU/Δt",
            "sU"
        };
    }

    return MetricRowTitles{
        "Cmin",
        "Cmax",
        "Cavg",
        "rC",
        "ΔC",
        "ΔC/Δt",
        "sC"
    };
}

QString FormatDurationMs(qint64 durationMs)
{
    const qint64 absMs = std::llabs(durationMs);
    const qint64 totalSeconds = absMs / 1000;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;
    const qint64 tenths = (absMs % 1000) / 100;

    if (minutes > 0)
        return QString("%1:%2.%3")
            .arg(minutes)
            .arg(seconds, 2, 10, QLatin1Char('0'))
            .arg(tenths);

    return QString("%1.%2 с").arg(seconds).arg(tenths);
}
} // namespace

QString TrendInfoFormatter::BuildMetricsQuickHelpHtml(const QString& concentrationUnits)
{
    return trTrendInfo(
        "<div style='max-width:460px;'>"
        "<b>Метрики окна тренда</b><br/>"
        "Все метрики считаются только по видимой части графика.<br/>"
        "<br/>"
        "<table cellspacing='0' cellpadding='3' border='0'>"
        "<tr><td><b>Cmin / Cmax / Cavg</b></td>"
        "<td><code>min(C), max(C), (1/N)&Sigma;C</code></td>"
        "<td>Минимум, максимум и среднее.</td></tr>"
        "<tr><td><b>rC</b></td>"
        "<td><code>Cmax - Cmin</code></td>"
        "<td>Размах концентрации.</td></tr>"
        "<tr><td><b>&Delta;C</b></td>"
        "<td><code>Clast - Cfirst</code></td>"
        "<td>Смещение от начала окна к концу.</td></tr>"
        "<tr><td><b>&Delta;C/&Delta;t</b></td>"
        "<td><code>(Clast - Cfirst) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения.</td></tr>"
        "<tr><td><b>sC</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(Ci - Cavg)<sup>2</sup>)</code></td>"
        "<td>Разброс и шум сигнала.</td></tr>"
        "<tr><td><b>Umin / Umax / Uavg</b></td>"
        "<td><code>min(U), max(U), (1/N)&Sigma;U</code></td>"
        "<td>Минимум, максимум и среднее по U.</td></tr>"
        "<tr><td><b>rU</b></td>"
        "<td><code>Umax - Umin</code></td>"
        "<td>Размах напряжения.</td></tr>"
        "<tr><td><b>&Delta;U</b></td>"
        "<td><code>Ulast - Ufirst</code></td>"
        "<td>Смещение напряжения.</td></tr>"
        "<tr><td><b>&Delta;U/&Delta;t</b></td>"
        "<td><code>(Ulast - Ufirst) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения U.</td></tr>"
        "<tr><td><b>sU</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(Ui - Uavg)<sup>2</sup>)</code></td>"
        "<td>Разброс напряжения.</td></tr>"
        "</table>"
        "<br/>"
        "Единицы концентрации: <b>%1</b>."
        "</div>")
        .arg(concentrationUnits.toHtmlEscaped());
}

QString TrendInfoFormatter::BuildRulerQuickHelpHtml(const QString& concentrationUnits)
{
    return trTrendInfo(
        "<div style='max-width:420px;'>"
        "<b>A/B-линейка</b><br/>"
        "Щёлкните по графику два раза, чтобы поставить точки <b>A</b> и <b>B</b>.<br/>"
        "Потом их можно перетаскивать мышью.<br/>"
        "<br/>"
        "<table cellspacing='0' cellpadding='3' border='0'>"
        "<tr><td><b>&Delta;t</b></td>"
        "<td><code>tB - tA</code></td>"
        "<td>Время между точками.</td></tr>"
        "<tr><td><b>&Delta;C</b></td>"
        "<td><code>CB - CA</code></td>"
        "<td>Изменение концентрации (%1).</td></tr>"
        "<tr><td><b>&Delta;U</b></td>"
        "<td><code>UB - UA</code></td>"
        "<td>Изменение напряжения, если U отображается.</td></tr>"
        "</table>"
        "<br/>"
        "Правая кнопка мыши по графику - точная установка или сброс A/B."
        "</div>")
        .arg(concentrationUnits.toHtmlEscaped());
}

QString TrendInfoFormatter::BuildNavigationQuickHelpHtml()
{
    return trTrendInfo(
        "<div style='max-width:340px;'>"
        "<b>Навигация</b><br/>"
        "Левая кнопка - двигать график.<br/>"
        "Колесо мыши - масштаб по времени.<br/>"
        "<br/>"
        "<b>Ctrl</b> или <b>Shift</b> с колесом меняют шаг масштаба.<br/>"
        "Средняя кнопка возвращает график в режим реального времени.<br/>"
        "Двойной щелчок по правой зоне <b>U</b> показывает или скрывает напряжение."
        "</div>");
}

QString TrendInfoFormatter::BuildMetricBadgeHtml(const QString& text, bool highlighted)
{
    return QString("<span style='%1'>%2</span>")
        .arg(MetricBadgeStyle(highlighted), text.toHtmlEscaped());
}

QString TrendInfoFormatter::BuildEmptyMetricBadgeHtml()
{
    return QString("<span style='%1'>-</span>").arg(MetricBadgeStyle(false));
}

QString TrendInfoFormatter::BuildMetricRowHtml(const QString& label,
                                               const QString& units,
                                               const QString& minValueHtml,
                                               const QString& maxValueHtml,
                                               const QString& avgValueHtml,
                                               const QString& rangeValueHtml,
                                               const QString& deltaValueHtml,
                                               const QString& rateValueHtml,
                                               const QString& stdValueHtml)
{
    const MetricRowTitles titles = BuildMetricRowTitles(label);
    return QString(
        "<tr>"
        "%1%2%3%4%5%6%7%8"
        "</tr>")
        .arg(MetricRowHeaderHtml(label, units))
        .arg(MetricCellHtml(titles.min, minValueHtml))
        .arg(MetricCellHtml(titles.max, maxValueHtml))
        .arg(MetricCellHtml(titles.avg, avgValueHtml))
        .arg(MetricCellHtml(titles.range, rangeValueHtml))
        .arg(MetricCellHtml(titles.drift, deltaValueHtml))
        .arg(MetricCellHtml(titles.driftRate, rateValueHtml))
        .arg(MetricCellHtml(titles.stddev, stdValueHtml));
}

QString TrendInfoFormatter::BuildStatsTableHtml(const QString& concentrationRowHtml, const QString& voltageRowHtml)
{
    return QString(
        "<table style='border-collapse:separate; border-spacing:0 3px; color:#404040;'>"
        "%1%2"
        "</table>")
        .arg(concentrationRowHtml, voltageRowHtml);
}

QString TrendInfoFormatter::BuildEmptyStatsHtml(const QString& concentrationUnits, bool showVoltage)
{
    const QString concentrationRow = BuildMetricRowHtml("C",
                                                        concentrationUnits,
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml(),
                                                        BuildEmptyMetricBadgeHtml());
    const QString voltageRow = showVoltage
        ? BuildMetricRowHtml("U",
                             "V",
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml())
        : QString();
    return BuildStatsTableHtml(concentrationRow, voltageRow);
}

QString TrendInfoFormatter::BuildRulerHintHtml()
{
    return trTrendInfo(
        "<span style='color:#4b5563;'>"
        "A/B-линейка: щёлкните по двум точкам графика, затем тяните A или B."
        "</span>");
}

QString TrendInfoFormatter::BuildRulerHtml(const QDateTime& timeA,
                                           double concentrationA,
                                           double voltageA,
                                           const QDateTime& timeB,
                                           double concentrationB,
                                           double voltageB,
                                           const QString& concentrationUnits,
                                           bool showVoltage)
{
    const qint64 deltaMs = timeA.msecsTo(timeB);
    const double deltaC = concentrationB - concentrationA;
    const double deltaU = voltageB - voltageA;

    QString html = trTrendInfo(
        "<span style='color:#374151;'><b>A/B</b>: "
        "&Delta;t = <b>%1</b> &nbsp;&nbsp; "
        "&Delta;C = <b>%2 %3</b>")
        .arg(FormatDurationMs(deltaMs).toHtmlEscaped())
        .arg(deltaC, 0, 'f', 3)
        .arg(concentrationUnits.toHtmlEscaped());

    if (showVoltage)
        html += trTrendInfo(" &nbsp;&nbsp; &Delta;U = <b>%1 В</b>").arg(deltaU, 0, 'f', 3);

    html += "</span>";
    return html;
}

QString TrendInfoFormatter::BuildLegendHtml(bool showVoltage)
{
    QString legend =
        trTrendInfo("<span style='color:#2878dc;'>■ Концентрация C(t)</span>"
                    "   <span style='color:#b43c96;'>◆ События</span>");
    if (showVoltage)
        legend += trTrendInfo("   <span style='color:#5a5a5a;'>■ Напряжение U(t)</span>");
    return legend;
}
} // namespace app::ui::trend
