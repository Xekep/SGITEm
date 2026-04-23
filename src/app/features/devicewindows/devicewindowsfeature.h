#ifndef APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H
#define APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H

#include <functional>

#include <QList>
#include <QString>

#include "app/presentation/controllers/devicewindowscontroller.h"
#include "device/protocolinfo.h"
#include "protocol/model/sgitempayload.h"

class QTableWidget;

namespace app::features::devicewindows
{
class DeviceWindowsFeature
{
public:
    using SystemInfoAction = app::ui::systeminfo::SystemInfoWindow::ContextAction;
    using SystemInfoActionHandler = std::function<void(int, SystemInfoAction, QWidget*)>;
    using SystemInfoDataReader = std::function<std::unique_ptr<protocol::model::SgitemData>(int)>;
    using CapabilitiesReader = std::function<device::DeviceCapabilities(int)>;
    using ProtocolNameReader = std::function<QString(int)>;
    using RangePredicate = std::function<bool(int)>;

    struct ShowSystemInfoContext
    {
        bool hasAccess = false;
        int row = -1;
        int workDeviceCount = 0;
        int baseAddr = 0;
        bool allowResetCalibration = false;
        bool allowResetCounters = false;
        bool allowResetSensorResource = false;
        QWidget* parent = nullptr;
        SystemInfoDataReader dataAt;
        CapabilitiesReader capabilitiesAt;
        ProtocolNameReader protocolNameAt;
        SystemInfoActionHandler onAction;
    };

    struct SyncSystemInfoPermissionsContext
    {
        bool allowResetCalibration = false;
        bool allowResetCounters = false;
        bool allowResetSensorResource = false;
        RangePredicate isAbsoluteAddrInRange;
    };

    app::ui::trend::TrendWindow* EnsureTrendWindow(int absoluteAddr, int sensorType);
    app::ui::trend::TrendWindow* TrendWindowAt(int absoluteAddr) const;

    app::ui::systeminfo::SystemInfoWindow* EnsureSystemInfoWindow(
        int absoluteAddr,
        QWidget* parent,
        const SystemInfoActionHandler& onAction);
    app::ui::systeminfo::SystemInfoWindow* SystemInfoWindowAt(int absoluteAddr) const;
    QList<int> OpenSystemInfoAddresses() const;

    void PopulateSystemInfoTable(QTableWidget* table,
                                 const protocol::model::SgitemData& data,
                                 const device::DeviceCapabilities& caps,
                                 const QString& protocolName) const;
    void ClearSystemInfoTable(QTableWidget* table) const;
    void ShowSystemInfoForRow(const ShowSystemInfoContext& context);
    void SyncSystemInfoPermissions(const SyncSystemInfoPermissionsContext& context);
    void UpdateSystemInfoWindow(int absoluteAddr,
                                const protocol::model::SgitemData& data,
                                const device::DeviceCapabilities& caps,
                                const QString& protocolName);
    void ClearSystemInfoWindow(int absoluteAddr);

    void CloseAll();

private:
    app::presentation::controllers::DeviceWindowsController controller_;
};
} // namespace app::features::devicewindows

#endif // APP_FEATURES_DEVICEWINDOWS_DEVICEWINDOWSFEATURE_H

