#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"

#include <QAction>
#include <QHeaderView>
#include <QMenu>
#include <QTableWidget>
#include <QVBoxLayout>

#include "app/core/utf8text.h"

namespace app::ui::systeminfo
{
namespace
{
constexpr int kRowCalibrationResetFirst = 1;
constexpr int kRowCalibrationResetLast = 13;
constexpr int kRowSensorResource = 14;
constexpr int kRowCountersFirst = 15;
constexpr int kRowCountersLast = 19;

QString systemInfoWindowTitle(int absoluteAddr)
{
    return app::core::utf8::u8s(u8"Системная информация - датчик %1").arg(absoluteAddr);
}

QString systemInfoWindowTitle(int absoluteAddr, uint serial)
{
    return app::core::utf8::u8s(u8"Системная информация - датчик %1 (SN %2)").arg(absoluteAddr).arg(serial);
}

QStringList systemInfoRows()
{
    return {
        app::core::utf8::u8s(u8"Версия ПО"),
        app::core::utf8::u8s(u8"Газовая смесь № 1"),
        app::core::utf8::u8s(u8"Напряжение при ПГС 1"),
        app::core::utf8::u8s(u8"Газовая смесь № 2"),
        app::core::utf8::u8s(u8"Напряжение при ПГС 2"),
        app::core::utf8::u8s(u8"Газовая смесь № 3"),
        app::core::utf8::u8s(u8"Напряжение при ПГС 3"),
        app::core::utf8::u8s(u8"Коэффициент A1"),
        app::core::utf8::u8s(u8"Коэффициент B1"),
        app::core::utf8::u8s(u8"Коэффициент A2"),
        app::core::utf8::u8s(u8"Коэффициент B2"),
        app::core::utf8::u8s(u8"Инф. о градуировке ПГС 1"),
        app::core::utf8::u8s(u8"Инф. о градуировке ПГС 2"),
        app::core::utf8::u8s(u8"Инф. о градуировке ПГС 3"),
        app::core::utf8::u8s(u8"Ресурс сенсора"),
        app::core::utf8::u8s(u8"Счётчик первых порогов"),
        app::core::utf8::u8s(u8"Счётчик вторых порогов"),
        app::core::utf8::u8s(u8"Счётчик перегрузок"),
        app::core::utf8::u8s(u8"Счётчик 1 темп. порога"),
        app::core::utf8::u8s(u8"Счётчик 2 темп. порога"),
        app::core::utf8::u8s(u8"Флаги устройства"),
        app::core::utf8::u8s(u8"Измеренная температура"),
        app::core::utf8::u8s(u8"Температурная поправка"),
        app::core::utf8::u8s(u8"Термокомп. коэфф. 1"),
        app::core::utf8::u8s(u8"Термокомп. коэфф. 2"),
        app::core::utf8::u8s(u8"Термокомп. коэфф. 3"),
        app::core::utf8::u8s(u8"Термокомп. коэфф. 4"),
        app::core::utf8::u8s(u8"Термокомп. порог 1"),
        app::core::utf8::u8s(u8"Термокомп. порог 2"),
        app::core::utf8::u8s(u8"Термокомп. порог 3")
    };
}
} // namespace

SystemInfoWindow::SystemInfoWindow(int absoluteAddrValue, QWidget* parent)
    : QMainWindow(parent)
    , absoluteAddr(absoluteAddrValue)
{
    windowchrome::applyNoMaximizeButtons(this, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(systemInfoWindowTitle(absoluteAddr));
    resize(720, 670);

    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    tableWidget = new QTableWidget(systemInfoRows().size(), 1, central);
    tableWidget->setObjectName("deviceSystemInfoTableWidget");
    tableWidget->setHorizontalHeaderLabels(QStringList() << app::core::utf8::u8s(u8"Значение"));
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
    tableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tableWidget, &QTableWidget::customContextMenuRequested, this, &SystemInfoWindow::showTableContextMenu);
    tableWidget->verticalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tableWidget->verticalHeader(),
            &QHeaderView::customContextMenuRequested,
            this,
            &SystemInfoWindow::showVerticalHeaderContextMenu);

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
    setWindowTitle(systemInfoWindowTitle(absoluteAddr, serial));
}

void SystemInfoWindow::setActionPermissions(bool allowResetCalibration, bool allowResetCounters, bool allowResetSensorResource)
{
    allowResetCalibrationAction = allowResetCalibration;
    allowResetCountersAction = allowResetCounters;
    allowResetSensorResourceAction = allowResetSensorResource;
}

void SystemInfoWindow::showTableContextMenu(const QPoint& pos)
{
    if (tableWidget == nullptr)
        return;

    const auto* item = tableWidget->itemAt(pos);
    if (item == nullptr)
        return;

    showContextMenuForRow(item->row(), tableWidget->viewport()->mapToGlobal(pos));
}

void SystemInfoWindow::showVerticalHeaderContextMenu(const QPoint& pos)
{
    if (tableWidget == nullptr || tableWidget->verticalHeader() == nullptr)
        return;

    const int row = tableWidget->verticalHeader()->logicalIndexAt(pos);
    if (row < 0 || row >= tableWidget->rowCount())
        return;

    showContextMenuForRow(row, tableWidget->verticalHeader()->viewport()->mapToGlobal(pos));
}

void SystemInfoWindow::showContextMenuForRow(int row, const QPoint& globalPos)
{
    QMenu menu(this);
    bool hasActions = false;

    if (row >= kRowCalibrationResetFirst && row <= kRowCalibrationResetLast && allowResetCalibrationAction)
    {
        auto* action = menu.addAction(app::core::utf8::u8s(u8"Обнулить градуировку"));
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCalibration);
        });
        hasActions = true;
    }

    if (row >= kRowCountersFirst && row <= kRowCountersLast && allowResetCountersAction)
    {
        auto* action = menu.addAction(app::core::utf8::u8s(u8"Сбросить счетчики"));
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCounters);
        });
        hasActions = true;
    }

    if (row == kRowSensorResource && allowResetSensorResourceAction)
    {
        auto* action = menu.addAction(app::core::utf8::u8s(u8"Сбросить ресурс сенсора"));
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetSensorResource);
        });
        hasActions = true;
    }

    if (!hasActions)
        return;

    menu.exec(globalPos);
}
} // namespace app::ui::systeminfo

