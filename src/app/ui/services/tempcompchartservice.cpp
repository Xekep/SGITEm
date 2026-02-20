#include "app/ui/services/tempcompchartservice.h"

#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QWidget>

#include "app/core/chart.h"
#include "app/ui/windowchrome.h"
#include "domain/sgitem.h"

namespace app::ui::services
{
void TempCompChartService::ShowFromContext(const Context& context) const
{
    if (!context.portOpen)
    {
        QMessageBox::information(context.parent, nullptr, "Порт не открыт. Запустите опрос.");
        return;
    }
    if (!context.connected || context.data == nullptr)
    {
        QMessageBox::information(
            context.parent, nullptr, "Нет данных для построения графика ТК. Сначала прочитайте настройки.");
        return;
    }

    const auto& data = *context.data;
    const bool hasTempComp = context.capabilities.supportsTempCompWrite;
    const bool ch4 = data.Type.SensorType == FLAG_CH4_TYPE;
    const bool noErr = data.PGS0 != 0 && data.PGS1 != 0;

    std::vector<app::core::points_arr> lines;
    if (hasTempComp && ch4 && noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-data.B1 / data.A1, 0);
        points.points << QPointF(data.uPGS0, data.PGS0);
        points.points << QPointF(data.uPGS1, data.PGS1);
        points.points << QPointF(data.uPGS2, data.PGS2);
        points.color = Qt::black;
        points.name = "CH4";
        lines.push_back(points);
    }
    else if (noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-data.B1 / data.A1, 0);
        points.points << QPointF(data.uPGS0, data.PGS0);
        points.points << QPointF(data.uPGS1, data.PGS1);
        points.color = Qt::black;
        points.name = "CO";
        lines.push_back(points);
    }

    if (lines.empty())
    {
        QMessageBox::information(context.parent, nullptr, "Недостаточно данных для построения графика ТК.");
        return;
    }

    auto* dialog = new QDialog(context.parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    windowchrome::applyNoMaximizeButtons(dialog, false);
    dialog->setWindowTitle("График ТК");
    dialog->resize(640, 420);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* axesLabel = new QLabel("Ось X: Напряжение U (В), ось Y: Концентрация C", dialog);
    axesLabel->setStyleSheet("color: #444;");
    layout->addWidget(axesLabel);

    QString coeffText;
    if (ch4 && hasTempComp)
    {
        coeffText = QString("Коэфф.: A1=%1, B1=%2, A2=%3, B2=%4")
                        .arg(QString::fromStdString(data.A1.toString(4)))
                        .arg(QString::fromStdString(data.B1.toString(4)))
                        .arg(QString::fromStdString(data.A2.toString(4)))
                        .arg(QString::fromStdString(data.B2.toString(4)));
    }
    else
    {
        coeffText = QString("Коэфф.: A1=%1, B1=%2")
                        .arg(QString::fromStdString(data.A1.toString(4)))
                        .arg(QString::fromStdString(data.B1.toString(4)));
    }

    auto* coeffLabel = new QLabel(coeffText, dialog);
    coeffLabel->setStyleSheet("color: #444;");
    layout->addWidget(coeffLabel);

    auto* plotHost = new QWidget(dialog);
    layout->addWidget(plotHost, 1);

    auto* chart = new app::core::Chart(plotHost);
    chart->Clear();
    for (const auto& points : lines)
        chart->AddLine(points);
    chart->SetToolTip(ch4 ? "Характеристика Метан" : "Характеристика Монооксид углерода");
    chart->SetVisible(true);

    dialog->show();
}
} // namespace app::ui::services
