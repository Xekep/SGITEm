#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"

#include <QAction>
#include <QHeaderView>
#include <QMenu>
#include <QTableWidget>
#include <QVBoxLayout>

namespace app::ui::systeminfo
{
namespace
{
constexpr int kRowCalibrationResetFirst = 1;
constexpr int kRowCalibrationResetLast = 13;
constexpr int kRowLifeCounter = 14;
constexpr int kRowCountersFirst = 15;
constexpr int kRowCountersLast = 19;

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
        "Коэффициент A1",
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
    setWindowTitle(QString("Системная информация - датчик %1").arg(absoluteAddr));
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
    setWindowTitle(QString("Системная информация - датчик %1 (SN %2)").arg(absoluteAddr).arg(serial));
}

void SystemInfoWindow::setActionPermissions(bool allowResetCalibration, bool allowResetCounters, bool allowResetLifetime)
{
    allowResetCalibrationAction = allowResetCalibration;
    allowResetCountersAction = allowResetCounters;
    allowResetLifetimeAction = allowResetLifetime;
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
        auto* action = menu.addAction("Обнулить градуировку");
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCalibration);
        });
        hasActions = true;
    }

    if (row >= kRowCountersFirst && row <= kRowCountersLast && allowResetCountersAction)
    {
        auto* action = menu.addAction("Сбросить счетчики");
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCounters);
        });
        hasActions = true;
    }

    if (row == kRowLifeCounter && allowResetLifetimeAction)
    {
        auto* action = menu.addAction("Сбросить время жизни");
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetLifetime);
        });
        hasActions = true;
    }

    if (!hasActions)
        return;

    menu.exec(globalPos);
}
} // namespace app::ui::systeminfo
