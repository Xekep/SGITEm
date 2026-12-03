#include "app/presentation/presenters/devicecontextmenupresenter.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>
#include <QPoint>
#include <QTableWidget>
#include <QWidget>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
namespace
{
void AddDeviceTitle(QMenu& menu, unsigned int serial)
{
    auto* title = menu.addAction(app::core::utf8::u8s(u8"Прибор № %1").arg(serial));
    title->setEnabled(false);
    menu.addSeparator();
}

QAction* AddDiscovery(QMenu& menu, bool visible)
{
    if (!visible)
        return nullptr;
    if (!menu.isEmpty())
        menu.addSeparator();
    return menu.addAction(app::core::utf8::u8s(u8"Автопоиск"));
}
}

std::optional<DeviceContextMenuPresenter::WorkAction> DeviceContextMenuPresenter::ShowWorkMenu(
    QWidget* parent,
    QTableWidget* table,
    const QPoint& localPos,
    const WorkMenuContext& context)
{
    if (table == nullptr)
        return std::nullopt;

    QMenu menu(parent);
    QAction* showTempCompChart = nullptr;
    QAction* showSystemInfo = nullptr;
    QAction* resetDevice = nullptr;
    if (context.serial)
    {
        AddDeviceTitle(menu, *context.serial);
        if (context.canShowTempCompChart)
            showTempCompChart = menu.addAction(app::core::utf8::u8s(u8"Характеристика"));
        if (context.canShowSystemInfo)
            showSystemInfo = menu.addAction(app::core::utf8::u8s(u8"Системная информация"));
        resetDevice = menu.addAction(app::core::utf8::u8s(u8"Сброс"));
    }
    const auto* discovery = AddDiscovery(menu, context.showDiscovery);
    if (menu.isEmpty())
        return std::nullopt;

    QAction* selected = menu.exec(table->viewport()->mapToGlobal(localPos));
    if (selected == nullptr)
        return std::nullopt;
    if (selected == discovery)
        return WorkAction::StartDiscovery;
    if (showTempCompChart != nullptr && selected == showTempCompChart)
        return WorkAction::ShowTempCompChart;
    if (showSystemInfo != nullptr && selected == showSystemInfo)
        return WorkAction::ShowSystemInfo;
    if (selected == resetDevice)
        return WorkAction::ResetDevice;
    return std::nullopt;
}

std::optional<DeviceContextMenuPresenter::CalibrationAction> DeviceContextMenuPresenter::ShowCalibrationMenu(
    QWidget* parent,
    QTableWidget* table,
    const QPoint& localPos,
    const CalibrationMenuContext& context)
{
    if (table == nullptr)
        return std::nullopt;

    QMenu menu(parent);
    QAction* calibrateByPgs = nullptr;
    QAction* showTempCompChart = nullptr;
    QAction* resetCalibration = nullptr;
    QAction* showSystemInfo = nullptr;
    QAction* resetDevice = nullptr;
    if (context.serial)
    {
        AddDeviceTitle(menu, *context.serial);
        if (context.showCalibrateByPgs)
            calibrateByPgs = menu.addAction(app::core::utf8::u8s(u8"Градуировать ПГС %1").arg(context.pgsNumber));
        if (context.canShowTempCompChart)
            showTempCompChart = menu.addAction(app::core::utf8::u8s(u8"Характеристика"));
        resetCalibration = menu.addAction(app::core::utf8::u8s(u8"Обнулить градуировку"));
        if (context.canShowSystemInfo)
            showSystemInfo = menu.addAction(app::core::utf8::u8s(u8"Системная информация"));
        resetDevice = menu.addAction(app::core::utf8::u8s(u8"Сброс"));
    }
    const auto* discovery = AddDiscovery(menu, context.showDiscovery);
    if (menu.isEmpty())
        return std::nullopt;

    QAction* selected = menu.exec(table->viewport()->mapToGlobal(localPos));
    if (selected == nullptr)
        return std::nullopt;
    if (selected == discovery)
        return CalibrationAction::StartDiscovery;
    if (showTempCompChart != nullptr && selected == showTempCompChart)
        return CalibrationAction::ShowTempCompChart;
    if (calibrateByPgs != nullptr && selected == calibrateByPgs)
        return CalibrationAction::CalibrateCurrentPgs;
    if (selected == resetCalibration)
        return CalibrationAction::ResetCalibration;
    if (showSystemInfo != nullptr && selected == showSystemInfo)
        return CalibrationAction::ShowSystemInfo;
    if (selected == resetDevice)
        return CalibrationAction::ResetDevice;
    return std::nullopt;
}
} // namespace app::presentation::presenters



