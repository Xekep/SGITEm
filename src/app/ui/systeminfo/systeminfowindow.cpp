#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"

#include <QAction>
#include <QCoreApplication>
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
        QCoreApplication::translate("SystemInfoWindow", "Версия ПО"),
        QCoreApplication::translate("SystemInfoWindow", "Газовая смесь № 1"),
        QCoreApplication::translate("SystemInfoWindow", "Напряжение при ПГС 1"),
        QCoreApplication::translate("SystemInfoWindow", "Газовая смесь № 2"),
        QCoreApplication::translate("SystemInfoWindow", "Напряжение при ПГС 2"),
        QCoreApplication::translate("SystemInfoWindow", "Газовая смесь № 3"),
        QCoreApplication::translate("SystemInfoWindow", "Напряжение при ПГС 3"),
        QCoreApplication::translate("SystemInfoWindow", "Коэффициент A1"),
        QCoreApplication::translate("SystemInfoWindow", "Коэффициент B1"),
        QCoreApplication::translate("SystemInfoWindow", "Коэффициент A2"),
        QCoreApplication::translate("SystemInfoWindow", "Коэффициент B2"),
        QCoreApplication::translate("SystemInfoWindow", "Инф. о градуировке ПГС 1"),
        QCoreApplication::translate("SystemInfoWindow", "Инф. о градуировке ПГС 2"),
        QCoreApplication::translate("SystemInfoWindow", "Инф. о градуировке ПГС 3"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик жизни"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик первых порогов"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик вторых порогов"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик перегрузок"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик 1 темп. порога"),
        QCoreApplication::translate("SystemInfoWindow", "Счётчик 2 темп. порога"),
        QCoreApplication::translate("SystemInfoWindow", "Флаги устройства"),
        QCoreApplication::translate("SystemInfoWindow", "Измеренная температура"),
        QCoreApplication::translate("SystemInfoWindow", "Температурная поправка"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. коэфф. 1"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. коэфф. 2"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. коэфф. 3"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. коэфф. 4"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. порог 1"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. порог 2"),
        QCoreApplication::translate("SystemInfoWindow", "Термокомп. порог 3")
    };
}
} // namespace

SystemInfoWindow::SystemInfoWindow(int absoluteAddrValue, QWidget* parent)
    : QMainWindow(parent)
    , absoluteAddr(absoluteAddrValue)
{
    windowchrome::applyNoMaximizeButtons(this, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Системная информация - датчик %1").arg(absoluteAddr));
    resize(720, 670);

    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    tableWidget = new QTableWidget(systemInfoRows().size(), 1, central);
    tableWidget->setObjectName("deviceSystemInfoTableWidget");
    tableWidget->setHorizontalHeaderLabels(QStringList() << tr("Значение"));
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
    setWindowTitle(tr("Системная информация - датчик %1 (SN %2)").arg(absoluteAddr).arg(serial));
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
        auto* action = menu.addAction(tr("Обнулить градуировку"));
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCalibration);
        });
        hasActions = true;
    }

    if (row >= kRowCountersFirst && row <= kRowCountersLast && allowResetCountersAction)
    {
        auto* action = menu.addAction(tr("Сбросить счетчики"));
        connect(action, &QAction::triggered, this, [this]() {
            emit contextActionRequested(absoluteAddr, ContextAction::ResetCounters);
        });
        hasActions = true;
    }

    if (row == kRowLifeCounter && allowResetLifetimeAction)
    {
        auto* action = menu.addAction(tr("Сбросить время жизни"));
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
