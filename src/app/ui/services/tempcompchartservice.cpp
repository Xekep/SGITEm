#include "app/ui/services/tempcompchartservice.h"

#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

#include "app/core/chart.h"
#include "app/ui/windowchrome.h"
#include "domain/sgitem.h"

namespace app::ui::services
{
namespace
{
QString fixedToString(const numeric::fixed& value, int precision = 4)
{
    return QString::fromStdString(value.toString(precision));
}

struct PlotRange
{
    double minX = 0.0;
    double maxX = 1.0;
    double minY = 0.0;
    double maxY = 1.0;
};

PlotRange computeRange(const QPolygonF& points)
{
    PlotRange result;
    if (points.isEmpty())
        return result;

    result.minX = result.maxX = points.first().x();
    result.minY = result.maxY = points.first().y();
    for (const QPointF& p : points)
    {
        result.minX = std::min(result.minX, p.x());
        result.maxX = std::max(result.maxX, p.x());
        result.minY = std::min(result.minY, p.y());
        result.maxY = std::max(result.maxY, p.y());
    }
    if (result.maxX - result.minX < 1e-9)
        result.maxX = result.minX + 1.0;
    if (result.maxY - result.minY < 1e-9)
        result.maxY = result.minY + 1.0;
    return result;
}

PlotRange withYPadding(const PlotRange& src, double fraction = 0.08)
{
    PlotRange padded = src;
    const double spanY = std::max(1e-6, src.maxY - src.minY);
    const double padY = spanY * fraction;
    padded.minY = src.minY - padY;
    padded.maxY = src.maxY + padY;
    return padded;
}

void extendTail(app::core::points_arr* line, double spanFraction = 0.06, double segFraction = 0.35)
{
    if (line == nullptr || line->points.size() < 2)
        return;

    const QPointF prev = line->points.at(line->points.size() - 2);
    const QPointF last = line->points.last();
    const PlotRange range = computeRange(line->points);

    const double spanX = std::max(1e-6, range.maxX - range.minX);
    const double dx = last.x() - prev.x();
    const double dy = last.y() - prev.y();
    const double sign = (dx >= 0.0) ? 1.0 : -1.0;
    const double tailDx = sign * std::max(std::abs(dx) * segFraction, spanX * spanFraction);
    const double slope = (std::abs(dx) < 1e-9) ? 0.0 : (dy / dx);
    const double tailDy = slope * tailDx;
    line->points << QPointF(last.x() + tailDx, last.y() + tailDy);
}

app::core::points_arr buildCoModelLine(const domain::SgitemData& data)
{
    app::core::points_arr points;
    points.color = QColor(31, 97, 141);
    points.name = "Модель CO";
    const double cAtZeroU = static_cast<float>(data.B1);
    points.points << QPointF(0.0, cAtZeroU)
                 << QPointF(data.uPGS0, data.PGS0)
                 << QPointF(data.uPGS1, data.PGS1);
    points.markerOffset = 1;
    points.markerCount = 2;
    extendTail(&points);
    return points;
}

app::core::points_arr buildCh4ModelLine(const domain::SgitemData& data)
{
    app::core::points_arr points;
    points.color = QColor(31, 97, 141);
    points.name = "Модель CH4";
    const double cAtZeroU = static_cast<float>(data.B1);
    points.points << QPointF(0.0, cAtZeroU)
                 << QPointF(data.uPGS0, data.PGS0)
                 << QPointF(data.uPGS1, data.PGS1)
                 << QPointF(data.uPGS2, data.PGS2);
    points.markerOffset = 1;
    points.markerCount = 3;
    extendTail(&points);
    return points;
}

app::core::points_arr buildCh4TempCompLineRaw(const domain::SgitemData& data)
{
    const double t0 = data.tcT0;
    const double t1 = data.tcT1;
    const double t2 = data.tcT2;
    const double t3 = std::max(t2 + 10.0, 60.0);
    const double c0 = static_cast<float>(data.tcC0);
    const double c1 = static_cast<float>(data.tcC1);
    const double c2 = static_cast<float>(data.tcC2);
    const double c3 = static_cast<float>(data.tcC3);

    app::core::points_arr points;
    points.color = QColor(214, 48, 49);
    points.name = "Термокомпенсация";
    points.useSecondaryAxes = true;
    // Step characteristic K(T): horizontal segments with vertical jumps at T0/T1/T2.
    points.points << QPointF(0.0, c0)
                 << QPointF(t0, c0)
                 << QPointF(t0, c1)
                 << QPointF(t1, c1)
                 << QPointF(t1, c2)
                 << QPointF(t2, c2)
                 << QPointF(t2, c3)
                 << QPointF(t3, c3);
    // Hide extrapolated edge points on K(T) axes: first (T=0) and last (T=t3).
    points.markerOffset = 1;
    const int markerCount = static_cast<int>(points.points.size()) - 2;
    points.markerCount = std::max(0, markerCount);
    extendTail(&points);
    return points;
}

app::core::points_arr mapSecondaryLineToPrimary(
    const app::core::points_arr& secondary,
    const PlotRange& secondaryRange,
    const PlotRange& primaryRange)
{
    app::core::points_arr mapped;
    mapped.color = secondary.color;
    mapped.name = secondary.name;
    mapped.markerOffset = secondary.markerOffset;
    mapped.markerCount = secondary.markerCount;
    mapped.useSecondaryAxes = secondary.useSecondaryAxes;

    const double sx = secondaryRange.maxX - secondaryRange.minX;
    const double sy = secondaryRange.maxY - secondaryRange.minY;
    const double px = primaryRange.maxX - primaryRange.minX;
    const double py = primaryRange.maxY - primaryRange.minY;

    for (const QPointF& p : secondary.points)
    {
        const double nx = (p.x() - secondaryRange.minX) / sx;
        const double ny = (p.y() - secondaryRange.minY) / sy;
        const double mx = primaryRange.minX + nx * px;
        const double my = primaryRange.minY + ny * py;
        mapped.points << QPointF(mx, my);
        mapped.valuePoints << p;
    }
    return mapped;
}
} // namespace

void TempCompChartService::ShowFromContext(const Context& context) const
{
    if (!context.portOpen)
    {
        QMessageBox::information(context.parent, nullptr, "Порт не открыт. Запустите опрос.");
        return;
    }
    if (!context.connected || context.data == nullptr)
    {
        QMessageBox::information(context.parent, nullptr,
                                 "Нет данных для построения характеристики. Сначала прочитайте настройки.");
        return;
    }

    const auto& data = *context.data;
    const bool isCh4 = data.Type.SensorType == FLAG_CH4_TYPE;
    const bool hasModel = (data.PGS0 != 0 || data.PGS1 != 0 || data.PGS2 != 0);

    app::core::points_arr modelLine = isCh4 ? buildCh4ModelLine(data) : buildCoModelLine(data);
    if (!hasModel || modelLine.points.size() < 2)
    {
        QMessageBox::information(context.parent, nullptr, "Недостаточно данных для построения характеристики.");
        return;
    }

    auto* dialog = new QDialog(context.parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    windowchrome::applyNoMaximizeButtons(dialog, false);
    dialog->setWindowTitle("Характеристика");
    dialog->resize(860, 520);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* title = new QLabel(isCh4 ? "Характеристика CH4" : "Характеристика CO", dialog);
    layout->addWidget(title);

    auto* legend = new QLabel(dialog);
    if (isCh4)
    {
        legend->setText("<span style='color:#1f618d;'>■ Модель C(U)</span>   "
                        "<span style='color:#d63031;'>■ Термокомпенсация K(T)</span>");
    }
    else
    {
        legend->setText("<span style='color:#1f618d;'>■ Модель C(U)</span>");
    }
    layout->addWidget(legend);

    auto* modelCoeff = new QLabel(
        isCh4 ? QString("Коэффициенты модели: A1=%1, B1=%2, A2=%3, B2=%4")
                     .arg(fixedToString(data.A1))
                     .arg(fixedToString(data.B1))
                     .arg(fixedToString(data.A2))
                     .arg(fixedToString(data.B2))
              : QString("Коэффициенты модели: A1=%1, B1=%2")
                    .arg(fixedToString(data.A1))
                    .arg(fixedToString(data.B1)),
        dialog);
    layout->addWidget(modelCoeff);

    if (isCh4)
    {
        auto* tempCoeff = new QLabel(
            QString("Коэффициенты термокомпенсации: C0=%1, C1=%2, C2=%3, C3=%4; T0=%5, T1=%6, T2=%7")
                .arg(fixedToString(data.tcC0))
                .arg(fixedToString(data.tcC1))
                .arg(fixedToString(data.tcC2))
                .arg(fixedToString(data.tcC3))
                .arg(data.tcT0)
                .arg(data.tcT1)
                .arg(data.tcT2),
            dialog);
        layout->addWidget(tempCoeff);
    }

    auto* chartHost = new QWidget(dialog);
    layout->addWidget(chartHost, 1);

    auto* chart = new app::core::Chart(chartHost);
    chart->Clear();
    chart->SetAxesOnMax(false);
    chart->SetAxisLabels("U, В", "C");
    chart->SetShowPointLabels(true);
    chart->SetSecondaryAxes(false, "", "", 0.0, 1.0, 0.0, 1.0);
    chart->AddLine(modelLine);

    if (isCh4)
    {
        const app::core::points_arr tempRaw = buildCh4TempCompLineRaw(data);
        const PlotRange modelRange = computeRange(modelLine.points);
        const PlotRange tempRange = withYPadding(computeRange(tempRaw.points));
        const app::core::points_arr tempMapped = mapSecondaryLineToPrimary(tempRaw, tempRange, modelRange);

        chart->AddLine(tempMapped);
        chart->SetSecondaryAxes(true, "T, °C", "K", tempRange.minX, tempRange.maxX, tempRange.minY, tempRange.maxY);
        chart->SetToolTip("Синий: модель C(U). Красный: термокомпенсация K(T). Оси K(T): справа/сверху.");
    }
    else
    {
        chart->SetToolTip("Модельная характеристика CO: C(U)");
    }

    chart->SetVisible(true);
    dialog->show();
}
} // namespace app::ui::services
