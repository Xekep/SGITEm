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
std::optional<DeviceContextMenuPresenter::WorkAction> DeviceContextMenuPresenter::ShowWorkMenu(
    QWidget* parent,
    QTableWidget* table,
    const QPoint& localPos,
    const WorkMenuContext& context)
{
    if (table == nullptr)
        return std::nullopt;

    QMenu menu(parent);
    QAction* title = menu.addAction(app::core::utf8::u8s(u8"Прибор № %1")
                                        .arg(context.serial));
    title->setEnabled(false);
    menu.addSeparator();

    QAction* showTempCompChart = nullptr;
    if (context.canShowTempCompChart)
        showTempCompChart = menu.addAction(app::core::utf8::u8s(u8"Характеристика"));
    QAction* showSystemInfo = nullptr;
    if (context.canShowSystemInfo)
        showSystemInfo = menu.addAction(app::core::utf8::u8s(u8"Системная информация"));
    QAction* resetDevice = menu.addAction(app::core::utf8::u8s(u8"Сброс"));

    QAction* selected = menu.exec(table->viewport()->mapToGlobal(localPos));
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
    QAction* title = menu.addAction(app::core::utf8::u8s(u8"Прибор № %1")
                                        .arg(context.serial));
    title->setEnabled(false);
    menu.addSeparator();

    QAction* calibrateByPgs = nullptr;
    if (context.showCalibrateByPgs)
        calibrateByPgs = menu.addAction(app::core::utf8::u8s(u8"Градуировать ПГС %1")
                                            .arg(context.pgsNumber));
    QAction* showTempCompChart = nullptr;
    if (context.canShowTempCompChart)
        showTempCompChart = menu.addAction(app::core::utf8::u8s(u8"Характеристика"));
    QAction* resetCalibration = menu.addAction(app::core::utf8::u8s(u8"Обнулить градуировку"));
    QAction* showSystemInfo = nullptr;
    if (context.canShowSystemInfo)
        showSystemInfo = menu.addAction(app::core::utf8::u8s(u8"Системная информация"));
    QAction* resetDevice = menu.addAction(app::core::utf8::u8s(u8"Сброс"));

    QAction* selected = menu.exec(table->viewport()->mapToGlobal(localPos));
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



