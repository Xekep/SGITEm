#include "app/presentation/controllers/devicewindowscontroller.h"

#include <QObject>
#include <QWidget>

#include <memory>

#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/trend/sgitemtrendwindowadapter.h"
#include "app/ui/trend/trendwindow.h"

namespace app::presentation::controllers
{
namespace
{
template <typename WindowT>
void pruneNullWindows(QHash<int, QPointer<WindowT>>& windows)
{
    for (auto it = windows.begin(); it != windows.end();)
    {
        if (it.value().isNull())
            it = windows.erase(it);
        else
            ++it;
    }
}
} // namespace

app::ui::trend::TrendWindow* DeviceWindowsController::EnsureTrendWindow(int absoluteAddr, int sensorType)
{
    pruneTrendWindows();
    auto window = trendWindows_.value(absoluteAddr);
    if (window == nullptr)
    {
        window = new app::ui::trend::TrendWindow(
            absoluteAddr,
            std::make_unique<app::ui::trend::SgitemTrendWindowAdapter>(sensorType),
            nullptr);
        window->setAttribute(Qt::WA_DeleteOnClose);
        trendWindows_.insert(absoluteAddr, window);
    }
    return window;
}

app::ui::trend::TrendWindow* DeviceWindowsController::TrendWindowAt(int absoluteAddr) const
{
    pruneTrendWindows();
    return trendWindows_.value(absoluteAddr);
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsController::EnsureSystemInfoWindow(
    int absoluteAddr,
    QWidget* parent,
    const SystemInfoActionHandler& onAction)
{
    pruneSystemInfoWindows();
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
    }
    return window;
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsController::SystemInfoWindowAt(int absoluteAddr) const
{
    pruneSystemInfoWindows();
    return systemInfoWindows_.value(absoluteAddr);
}

QList<int> DeviceWindowsController::OpenSystemInfoAddresses() const
{
    pruneSystemInfoWindows();
    return systemInfoWindows_.keys();
}

void DeviceWindowsController::CloseAll()
{
    pruneTrendWindows();
    const auto trendList = trendWindows_.values();
    for (const auto& window : trendList)
    {
        if (window != nullptr)
            window->close();
    }
    trendWindows_.clear();

    pruneSystemInfoWindows();
    const auto sysInfoList = systemInfoWindows_.values();
    for (const auto& window : sysInfoList)
    {
        if (window != nullptr)
            window->close();
    }
    systemInfoWindows_.clear();
}

void DeviceWindowsController::pruneTrendWindows() const
{
    pruneNullWindows(trendWindows_);
}

void DeviceWindowsController::pruneSystemInfoWindows() const
{
    pruneNullWindows(systemInfoWindows_);
}
} // namespace app::presentation::controllers
