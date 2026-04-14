#include "app/ui/services/tempcompchartservice.h"

#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

#include "app/core/chart.h"
#include "app/core/utf8text.h"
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

QString modelLineName(bool isCh4)
{
    return isCh4 ? app::core::utf8::u8s(u8"Модель CH4") : app::core::utf8::u8s(u8"Модель CO");
}

QString chartWindowTitle(const protocol::model::SgitemData& data)
{
    return app::core::utf8::u8s(u8"Характеристика - датчик %1 (SN %2)").arg(data.Nnum).arg(data.Snum);
}

QString chartTitle(bool isCh4)
{
    return isCh4 ? app::core::utf8::u8s(u8"Характеристика CH4") : app::core::utf8::u8s(u8"Характеристика CO");
}

QString legendHtml(bool isCh4)
{
    if (isCh4)
    {
        return app::core::utf8::u8s(
            u8"<span style='color:#1f618d;'>■ Модель C(U)</span>   <span style='color:#d63031;'>■ Термокомпенсация K(T)</span>");
    }
    return app::core::utf8::u8s(u8"<span style='color:#1f618d;'>■ Модель C(U)</span>");
}

QString modelCoefficientsText(const protocol::model::SgitemData& data, bool isCh4)
{
    return isCh4
        ? app::core::utf8::u8s(u8"Коэффициенты модели: A1=%1, B1=%2, A2=%3, B2=%4")
              .arg(fixedToString(data.A1))
              .arg(fixedToString(data.B1))
              .arg(fixedToString(data.A2))
              .arg(fixedToString(data.B2))
        : app::core::utf8::u8s(u8"Коэффициенты модели: A1=%1, B1=%2")
              .arg(fixedToString(data.A1))
              .arg(fixedToString(data.B1));
}

QString tempCompCoefficientsText(const protocol::model::SgitemData& data)
{
    return app::core::utf8::u8s(u8"Коэффициенты термокомпенсации: C0=%1, C1=%2, C2=%3, C3=%4; T0=%5, T1=%6, T2=%7")
        .arg(fixedToString(data.tcC0))
        .arg(fixedToString(data.tcC1))
        .arg(fixedToString(data.tcC2))
        .arg(fixedToString(data.tcC3))
        .arg(data.tcT0)
        .arg(data.tcT1)
        .arg(data.tcT2);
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

app::core::points_arr buildCoModelLine(const protocol::model::SgitemData& data)
{
    app::core::points_arr points;
    points.color = QColor(31, 97, 141);
    points.name = modelLineName(false);
    const double cAtZeroU = static_cast<float>(data.B1);
    points.points << QPointF(0.0, cAtZeroU)
                 << QPointF(data.uPGS0, data.PGS0)
                 << QPointF(data.uPGS1, data.PGS1);
    points.markerOffset = 1;
    points.markerCount = 2;
    extendTail(&points);
    return points;
}

app::core::points_arr buildCh4ModelLine(const protocol::model::SgitemData& data)
{
    app::core::points_arr points;
    points.color = QColor(31, 97, 141);
    points.name = modelLineName(true);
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

app::core::points_arr buildCh4TempCompLineRaw(const protocol::model::SgitemData& data)
{
    const double t1 = data.tcT0;
    const double t2 = data.tcT1;
    const double t3 = data.tcT2;
    const double tMax = std::max(t3 + 10.0, 60.0);
    const double k1 = static_cast<float>(data.tcC0);
    const double k2 = static_cast<float>(data.tcC1);
    const double k3 = static_cast<float>(data.tcC2);
    const double k4 = static_cast<float>(data.tcC3);

    app::core::points_arr points;
    points.color = QColor(214, 48, 49);
    points.name = app::core::utf8::u8s(u8"Термокомпенсация");
    points.useSecondaryAxes = true;
    // Step law:
    // K4 for T < T1; K1 for T >= T1; K2 for T >= T2; K3 for T >= T3.
    points.points << QPointF(0.0, k4)
                 << QPointF(t1, k4)
                 << QPointF(t1, k1)
                 << QPointF(t2, k1)
                 << QPointF(t2, k2)
                 << QPointF(t3, k2)
                 << QPointF(t3, k3)
                 << QPointF(tMax, k3);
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

TempCompChartService::WindowState* TempCompChartService::ensureWindow(const Context& context, bool isCh4)
{
    if (context.absoluteAddr < 0)
        return nullptr;

    auto it = windows_.find(context.absoluteAddr);
    if (it != windows_.end() && it->second.dialog != nullptr)
        return &it->second;

    if (!context.createIfMissing)
        return nullptr;

    WindowState state;
    state.dialog = new QDialog(context.parent);
    state.dialog->setAttribute(Qt::WA_DeleteOnClose);
    windowchrome::applyNoMaximizeButtons(state.dialog, false);
    state.dialog->resize(860, 520);

    auto* layout = new QVBoxLayout(state.dialog);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    state.title = new QLabel(chartTitle(isCh4), state.dialog);
    layout->addWidget(state.title);

    state.legend = new QLabel(state.dialog);
    layout->addWidget(state.legend);

    state.modelCoeff = new QLabel(state.dialog);
    layout->addWidget(state.modelCoeff);

    state.tempCoeff = new QLabel(state.dialog);
    layout->addWidget(state.tempCoeff);

    state.chartHost = new QWidget(state.dialog);
    layout->addWidget(state.chartHost, 1);

    state.chart = new app::core::Chart(state.chartHost);

    windows_[context.absoluteAddr] = state;
    QObject::connect(state.dialog, &QObject::destroyed, [this, key = context.absoluteAddr]() {
        windows_.erase(key);
    });

    return &windows_[context.absoluteAddr];
}

void TempCompChartService::rebuildChart(WindowState& windowState,
                                        const protocol::model::SgitemData& data,
                                        bool isCh4,
                                        const device::DeviceCapabilities&) const
{
    if (windowState.dialog == nullptr || windowState.chart == nullptr)
        return;

    windowState.dialog->setWindowTitle(chartWindowTitle(data));

    if (windowState.title != nullptr)
        windowState.title->setText(chartTitle(isCh4));

    if (windowState.legend != nullptr)
        windowState.legend->setText(legendHtml(isCh4));

    if (windowState.modelCoeff != nullptr)
        windowState.modelCoeff->setText(modelCoefficientsText(data, isCh4));

    if (windowState.tempCoeff != nullptr)
    {
        windowState.tempCoeff->setVisible(isCh4);
        if (isCh4)
            windowState.tempCoeff->setText(tempCompCoefficientsText(data));
    }

    app::core::points_arr modelLine = isCh4 ? buildCh4ModelLine(data) : buildCoModelLine(data);

    windowState.chart->Clear();
    windowState.chart->SetAxesOnMax(false);
    windowState.chart->SetAxisLabels(
        app::core::utf8::u8s(u8"U, В"),
        isCh4 ? app::core::utf8::u8s(u8"C, об.%") : app::core::utf8::u8s(u8"C, ppm"));
    windowState.chart->SetShowPointLabels(true);
    windowState.chart->SetSecondaryAxes(false, "", "", 0.0, 1.0, 0.0, 1.0);
    windowState.chart->AddLine(modelLine);

    if (isCh4)
    {
        const app::core::points_arr tempRaw = buildCh4TempCompLineRaw(data);
        const PlotRange modelRange = computeRange(modelLine.points);
        const PlotRange tempRange = withYPadding(computeRange(tempRaw.points));
        const app::core::points_arr tempMapped = mapSecondaryLineToPrimary(tempRaw, tempRange, modelRange);

        windowState.chart->AddLine(tempMapped);
        windowState.chart->SetSecondaryAxes(
            true,
            app::core::utf8::u8s(u8"T, °C"),
            QStringLiteral("K"),
            tempRange.minX,
            tempRange.maxX,
            tempRange.minY,
            tempRange.maxY);
        windowState.chart->SetToolTip(
            app::core::utf8::u8s(u8"Синий: модель C(U). Красный: термокомпенсация K(T). Оси K(T): справа/сверху."));
    }
    else
    {
        windowState.chart->SetToolTip(app::core::utf8::u8s(u8"Модельная характеристика CO: C(U)"));
    }

    windowState.chart->SetVisible(true);
}

void TempCompChartService::ShowFromContext(const Context& context)
{
    if (!context.portOpen)
    {
        if (context.createIfMissing)
            QMessageBox::information(context.parent, nullptr, app::core::utf8::u8s(u8"Порт не открыт. Запустите опрос."));
        return;
    }
    if (!context.connected || context.data == nullptr)
    {
        if (context.createIfMissing)
            QMessageBox::information(context.parent, nullptr,
                                     app::core::utf8::u8s(u8"Нет данных для построения характеристики. Сначала прочитайте настройки."));
        return;
    }

    const auto& data = *context.data;
    const bool isCh4 = data.Type.SensorType == FLAG_CH4_TYPE;
    const bool hasModel = (data.PGS0 != 0 || data.PGS1 != 0 || data.PGS2 != 0);
    if (!hasModel)
    {
        if (context.createIfMissing)
            QMessageBox::information(context.parent, nullptr, app::core::utf8::u8s(u8"Недостаточно данных для построения характеристики."));
        return;
    }

    WindowState* windowState = ensureWindow(context, isCh4);
    if (windowState == nullptr)
        return;

    rebuildChart(*windowState, data, isCh4, context.capabilities);
    if (windowState->dialog != nullptr && context.createIfMissing)
    {
        windowState->dialog->show();
        windowState->dialog->raise();
        windowState->dialog->activateWindow();
    }
}
} // namespace app::ui::services
