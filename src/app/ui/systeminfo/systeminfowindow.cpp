#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"

#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

namespace app::ui::systeminfo
{
namespace
{
QStringList systemInfoRows()
{
    return {
        "Версия ПО",
        "Газовая смесь № 1",
        "Напряжение при ПГС 1",
        "Газовая смесь № 2",
        "Напряжение при ПГС 2",
        "Газовая смесь № 3",
        "Напряжение при ПГС 3",
        "Коэффициент А1",
        "Коэффициент B1",
        "Коэффициент A2",
        "Коэффициент B2",
        "Инф. о градуировке ПГС 1",
        "Инф. о градуировке ПГС 2",
        "Инф. о градуировке ПГС 3",
        "Счётчик жизни",
        "Счётчик первых порогов",
        "Счётчик вторых порогов",
        "Счётчик перегрузок",
        "Счётчик 1 темп. порога",
        "Счётчик 2 темп. порога",
        "Флаги устройства",
        "Измеренная температура",
        "Температурная поправка",
        "Термокомп. коэфф. 1",
        "Термокомп. коэфф. 2",
        "Термокомп. коэфф. 3",
        "Термокомп. коэфф. 4",
        "Термокомп. порог 1",
        "Термокомп. порог 2",
        "Термокомп. порог 3"
    };
}
} // namespace

SystemInfoWindow::SystemInfoWindow(int absoluteAddrValue, QWidget* parent)
    : QMainWindow(parent)
    , absoluteAddr(absoluteAddrValue)
{
    windowchrome::applyNoMaximizeButtons(this, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(QString("Системная информация — датчик %1").arg(absoluteAddr));
    resize(720, 670);

    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    tableWidget = new QTableWidget(systemInfoRows().size(), 1, central);
    tableWidget->setObjectName("deviceSystemInfoTableWidget");
    tableWidget->setHorizontalHeaderLabels(QStringList() << "Значение");
    tableWidget->setVerticalHeaderLabels(systemInfoRows());
    tableWidget->setAlternatingRowColors(true);
    tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableWidget->setSelectionMode(QAbstractItemView::NoSelection);
    tableWidget->setSelectionBehavior(QAbstractItemView::SelectItems);
    tableWidget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tableWidget->verticalHeader()->setDefaultSectionSize(26);
    tableWidget->verticalHeader()->setMinimumSectionSize(24);
    tableWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    tableWidget->setStyleSheet(
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }");

    for (int row = 0; row < tableWidget->rowCount(); ++row)
    {
        auto* item = new QTableWidgetItem();
        item->setTextAlignment(Qt::AlignCenter);
        tableWidget->setItem(row, 0, item);
    }

    layout->addWidget(tableWidget, 1);
}

void SystemInfoWindow::setDeviceSerial(uint serial)
{
    setWindowTitle(QString("Системная информация — датчик %1 (SN %2)").arg(absoluteAddr).arg(serial));
}
} // namespace app::ui::systeminfo
