#include "app/presentation/controllers/devicewindowscontroller.h"

#include <QObject>
#include <QWidget>

#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/trend/trendwindow.h"

namespace app::ui::controllers
{
app::ui::trend::TrendWindow* DeviceWindowsController::EnsureTrendWindow(int absoluteAddr, int sensorType)
{
    auto window = trendWindows_.value(absoluteAddr);
    if (window == nullptr)
    {
        window = new app::ui::trend::TrendWindow(absoluteAddr, sensorType, nullptr);
        window->setAttribute(Qt::WA_DeleteOnClose);
        trendWindows_.insert(absoluteAddr, window);
        QObject::connect(window, &QObject::destroyed, [this, absoluteAddr]() {
            trendWindows_.remove(absoluteAddr);
        });
    }
    return window;
}

app::ui::trend::TrendWindow* DeviceWindowsController::TrendWindowAt(int absoluteAddr) const
{
    return trendWindows_.value(absoluteAddr);
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsController::EnsureSystemInfoWindow(
    int absoluteAddr,
    QWidget* parent,
    const SystemInfoActionHandler& onAction)
{
    auto window = systemInfoWindows_.value(absoluteAddr);
    if (window == nullptr)
    {
        window = new app::ui::systeminfo::SystemInfoWindow(absoluteAddr, parent);
        window->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(window,
                         &app::ui::systeminfo::SystemInfoWindow::contextActionRequested,
                         [onAction, window](int requestedAbsoluteAddr, SystemInfoAction action) {
                             if (onAction)
                                 onAction(requestedAbsoluteAddr, action, window);
                         });
        systemInfoWindows_.insert(absoluteAddr, window);
        QObject::connect(window, &QObject::destroyed, [this, absoluteAddr]() {
            systemInfoWindows_.remove(absoluteAddr);
        });
    }
    return window;
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsController::SystemInfoWindowAt(int absoluteAddr) const
{
    return systemInfoWindows_.value(absoluteAddr);
}

void DeviceWindowsController::CloseAll()
{
    const auto trendList = trendWindows_.values();
    for (const auto& window : trendList)
    {
        if (window != nullptr)
            window->close();
    }
    trendWindows_.clear();

    const auto sysInfoList = systemInfoWindows_.values();
    for (const auto& window : sysInfoList)
    {
        if (window != nullptr)
            window->close();
    }
    systemInfoWindows_.clear();
}
} // namespace app::ui::controllers
