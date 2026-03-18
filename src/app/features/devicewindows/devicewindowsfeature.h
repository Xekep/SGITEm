#ifndef APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H
#define APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H

#include <functional>

#include <QList>
#include <QString>

#include "app/presentation/controllers/devicewindowscontroller.h"
#include "protocol/model/sgitempayload.h"

class QTableWidget;

namespace device
{
struct DeviceCapabilities;
}

namespace app::features::devicewindows
{
class DeviceWindowsFeature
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

    void PopulateSystemInfoTable(QTableWidget* table,
                                 const domain::SgitemData& data,
                                 const device::DeviceCapabilities& caps,
                                 const QString& protocolName) const;
    void ClearSystemInfoTable(QTableWidget* table) const;

    void CloseAll();

private:
    app::presentation::controllers::DeviceWindowsController controller_;
};
} // namespace app::features::devicewindows

#endif // APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H
