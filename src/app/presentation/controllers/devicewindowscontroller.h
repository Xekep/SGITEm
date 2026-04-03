#ifndef APP_UI_CONTROLLERS_DEVICEWINDOWSCONTROLLER_H
#define APP_UI_CONTROLLERS_DEVICEWINDOWSCONTROLLER_H

#include <functional>

#include <QList>
#include <QHash>
#include <QPointer>

#include "app/ui/systeminfo/systeminfowindow.h"

class QWidget;

namespace app::ui::trend
{
class TrendWindow;
}

namespace app::presentation::controllers
{
class DeviceWindowsController
{
public:
    using SystemInfoAction = app::ui::systeminfo::SystemInfoWindow::ContextAction;
    using SystemInfoActionHandler = std::function<void(int, SystemInfoAction, QWidget*)>;

    app::ui::trend::TrendWindow* EnsureTrendWindow(int absoluteAddr, int sensorType);
    app::ui::trend::TrendWindow* TrendWindowAt(int absoluteAddr) const;

    app::ui::systeminfo::SystemInfoWindow* EnsureSystemInfoWindow(
        int absoluteAddr,
        QWidget* parent,
        const SystemInfoActionHandler& onAction);
    app::ui::systeminfo::SystemInfoWindow* SystemInfoWindowAt(int absoluteAddr) const;
    QList<int> OpenSystemInfoAddresses() const;

    void CloseAll();

private:
    void pruneTrendWindows() const;
    void pruneSystemInfoWindows() const;

    mutable QHash<int, QPointer<app::ui::trend::TrendWindow>> trendWindows_;
    mutable QHash<int, QPointer<app::ui::systeminfo::SystemInfoWindow>> systemInfoWindows_;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_DEVICEWINDOWSCONTROLLER_H



