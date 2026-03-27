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

QString MetricRowHeaderHtml(const TrendChannelSpec& channel)
{
    return QString(
        "<td width='74' style='padding:2px 6px 4px 0; vertical-align:top;'>"
        "<div style='font-weight:700; color:#1f2937;'>%1</div>"
        "<div style='font-size:11px; color:#6b7280;'>%2</div>"
        "</td>")
        .arg(channel.label.toHtmlEscaped(), channel.units.toHtmlEscaped());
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

MetricRowTitles BuildMetricRowTitles(const TrendChannelSpec& channel)
{
    const QString label = channel.label.trimmed().isEmpty() ? QStringLiteral("Y") : channel.label.trimmed();
    return MetricRowTitles{
        QStringLiteral("%1min").arg(label),
        QStringLiteral("%1max").arg(label),
        QStringLiteral("%1avg").arg(label),
        QStringLiteral("r%1").arg(label),
        QStringLiteral("Δ%1").arg(label),
        QStringLiteral("Δ%1/Δt").arg(label),
        QStringLiteral("s%1").arg(label)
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

QString ChannelWithUnits(const TrendChannelSpec& channel)
{
    if (channel.units.isEmpty())
        return channel.label;
    return QStringLiteral("%1 (%2)").arg(channel.label, channel.units);
}

QString ChannelValueText(const TrendChannelSpec& channel, double value)
{
    if (channel.units.isEmpty())
        return QStringLiteral("%1").arg(value, 0, 'f', 3);
    return QStringLiteral("%1 %2").arg(value, 0, 'f', 3).arg(channel.units);
}

QString ChannelRateText(const TrendChannelSpec& channel, double value)
{
    if (channel.units.isEmpty())
        return QStringLiteral("%1 /min").arg(value, 0, 'f', 3);
    return QStringLiteral("%1 %2/min").arg(value, 0, 'f', 3).arg(channel.units);
}
} // namespace

QString TrendInfoFormatter::BuildMetricsQuickHelpHtml(const TrendDisplaySpec& displaySpec)
{
    const QString primaryLabel = displaySpec.primary.label.toHtmlEscaped();
    const QString secondaryLabel = displaySpec.secondary.label.toHtmlEscaped();
    const QString primaryUnits = displaySpec.primary.units.toHtmlEscaped();
    const QString secondaryUnits = displaySpec.secondary.units.toHtmlEscaped();
    return trTrendInfo(
        "<div style='max-width:480px;'>"
        "<b>Метрики окна тренда</b><br/>"
        "Все метрики считаются только по видимой части графика.<br/>"
        "<br/>"
        "<table cellspacing='0' cellpadding='3' border='0'>"
        "<tr><td><b>%1min / %1max / %1avg</b></td>"
        "<td><code>min(%1), max(%1), (1/N)&Sigma;%1</code></td>"
        "<td>Минимум, максимум и среднее по основному каналу.</td></tr>"
        "<tr><td><b>r%1</b></td>"
        "<td><code>%1max - %1min</code></td>"
        "<td>Размах основного канала.</td></tr>"
        "<tr><td><b>&Delta;%1</b></td>"
        "<td><code>%1last - %1first</code></td>"
        "<td>Смещение от начала окна к концу.</td></tr>"
        "<tr><td><b>&Delta;%1/&Delta;t</b></td>"
        "<td><code>(%1last - %1first) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения основного канала.</td></tr>"
        "<tr><td><b>s%1</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(%1i - %1avg)<sup>2</sup>)</code></td>"
        "<td>Разброс и шум основного канала.</td></tr>"
        "<tr><td><b>%2min / %2max / %2avg</b></td>"
        "<td><code>min(%2), max(%2), (1/N)&Sigma;%2</code></td>"
        "<td>Минимум, максимум и среднее по дополнительному каналу.</td></tr>"
        "<tr><td><b>r%2</b></td>"
        "<td><code>%2max - %2min</code></td>"
        "<td>Размах дополнительного канала.</td></tr>"
        "<tr><td><b>&Delta;%2</b></td>"
        "<td><code>%2last - %2first</code></td>"
        "<td>Смещение дополнительного канала.</td></tr>"
        "<tr><td><b>&Delta;%2/&Delta;t</b></td>"
        "<td><code>(%2last - %2first) / (tlast - tfirst)</code></td>"
        "<td>Средняя скорость изменения дополнительного канала.</td></tr>"
        "<tr><td><b>s%2</b></td>"
        "<td><code>&radic;((1/N)&Sigma;(%2i - %2avg)<sup>2</sup>)</code></td>"
        "<td>Разброс дополнительного канала.</td></tr>"
        "</table>"
        "<br/>"
        "Основной канал: <b>%3</b>.<br/>"
        "Дополнительный канал: <b>%4</b>."
        "</div>")
        .arg(primaryLabel)
        .arg(secondaryLabel)
        .arg(ChannelWithUnits(displaySpec.primary).toHtmlEscaped())
        .arg(ChannelWithUnits(displaySpec.secondary).toHtmlEscaped());
}

QString TrendInfoFormatter::BuildRulerQuickHelpHtml(const TrendDisplaySpec& displaySpec)
{
    const QString primaryLabel = displaySpec.primary.label.toHtmlEscaped();
    const QString secondaryLabel = displaySpec.secondary.label.toHtmlEscaped();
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
        "<tr><td><b>&Delta;%1</b></td>"
        "<td><code>%1B - %1A</code></td>"
        "<td>Изменение основного канала.</td></tr>"
        "<tr><td><b>&Delta;%2</b></td>"
        "<td><code>%2B - %2A</code></td>"
        "<td>Изменение дополнительного канала, если он отображается.</td></tr>"
        "</table>"
        "<br/>"
        "Правая кнопка мыши по графику — точная установка или сброс A/B."
        "</div>")
        .arg(primaryLabel)
        .arg(secondaryLabel);
}

QString TrendInfoFormatter::BuildNavigationQuickHelpHtml()
{
    return trTrendInfo(
        "<div style='max-width:340px;'>"
        "<b>Навигация</b><br/>"
        "Левая кнопка — двигать график.<br/>"
        "Колесо мыши — масштаб по времени.<br/>"
        "<br/>"
        "<b>Ctrl</b> или <b>Shift</b> с колесом меняют шаг масштаба.<br/>"
        "Средняя кнопка возвращает график в режим реального времени.<br/>"
        "Двойной щелчок по правой зоне показывает или скрывает дополнительный канал."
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

QString TrendInfoFormatter::BuildMetricRowHtml(const TrendChannelSpec& channel,
                                               const QString& minValueHtml,
                                               const QString& maxValueHtml,
                                               const QString& avgValueHtml,
                                               const QString& rangeValueHtml,
                                               const QString& deltaValueHtml,
                                               const QString& rateValueHtml,
                                               const QString& stdValueHtml)
{
    const MetricRowTitles titles = BuildMetricRowTitles(channel);
    return QString(
        "<tr>"
        "%1%2%3%4%5%6%7%8"
        "</tr>")
        .arg(MetricRowHeaderHtml(channel))
        .arg(MetricCellHtml(titles.min, minValueHtml))
        .arg(MetricCellHtml(titles.max, maxValueHtml))
        .arg(MetricCellHtml(titles.avg, avgValueHtml))
        .arg(MetricCellHtml(titles.range, rangeValueHtml))
        .arg(MetricCellHtml(titles.drift, deltaValueHtml))
        .arg(MetricCellHtml(titles.driftRate, rateValueHtml))
        .arg(MetricCellHtml(titles.stddev, stdValueHtml));
}

QString TrendInfoFormatter::BuildStatsTableHtml(const QString& primaryRowHtml, const QString& secondaryRowHtml)
{
    return QString(
        "<table style='border-collapse:separate; border-spacing:0 3px; color:#404040;'>"
        "%1%2"
        "</table>")
        .arg(primaryRowHtml, secondaryRowHtml);
}

QString TrendInfoFormatter::BuildEmptyStatsHtml(const TrendDisplaySpec& displaySpec, bool showSecondary)
{
    const QString primaryRow = BuildMetricRowHtml(displaySpec.primary,
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml(),
                                                  BuildEmptyMetricBadgeHtml());
    const QString secondaryRow = showSecondary
        ? BuildMetricRowHtml(displaySpec.secondary,
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml(),
                             BuildEmptyMetricBadgeHtml())
        : QString();
    return BuildStatsTableHtml(primaryRow, secondaryRow);
}

QString TrendInfoFormatter::BuildRulerHintHtml()
{
    return trTrendInfo(
        "<span style='color:#4b5563;'>"
        "A/B-линейка: щёлкните по двум точкам графика, затем тяните A или B."
        "</span>");
}

QString TrendInfoFormatter::BuildRulerHtml(const QDateTime& timeA,
                                           double primaryValueA,
                                           double secondaryValueA,
                                           const QDateTime& timeB,
                                           double primaryValueB,
                                           double secondaryValueB,
                                           const TrendDisplaySpec& displaySpec,
                                           bool showSecondary)
{
    const qint64 deltaMs = timeA.msecsTo(timeB);
    const double primaryDelta = primaryValueB - primaryValueA;
    const double secondaryDelta = secondaryValueB - secondaryValueA;

    QString html = trTrendInfo(
        "<span style='color:#374151;'><b>A/B</b>: "
        "&Delta;t = <b>%1</b> &nbsp;&nbsp; "
        "&Delta;%2 = <b>%3</b>")
        .arg(FormatDurationMs(deltaMs).toHtmlEscaped())
        .arg(displaySpec.primary.label.toHtmlEscaped())
        .arg(ChannelValueText(displaySpec.primary, primaryDelta).toHtmlEscaped());

    if (showSecondary)
    {
        html += trTrendInfo(" &nbsp;&nbsp; &Delta;%1 = <b>%2</b>")
            .arg(displaySpec.secondary.label.toHtmlEscaped())
            .arg(ChannelValueText(displaySpec.secondary, secondaryDelta).toHtmlEscaped());
    }

    html += "</span>";
    return html;
}

QString TrendInfoFormatter::BuildLegendHtml(const TrendDisplaySpec& displaySpec, bool showSecondary)
{
    QString legend = QString(
        "<span style='color:#2878dc;'>■ %1(t)</span>"
        "   <span style='color:#b43c96;'>◆ События</span>")
        .arg(displaySpec.primary.label.toHtmlEscaped());
    if (showSecondary)
    {
        legend += QString("   <span style='color:#5a5a5a;'>■ %1(t)</span>")
            .arg(displaySpec.secondary.label.toHtmlEscaped());
    }
    return legend;
}
} // namespace app::ui::trend
