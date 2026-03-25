#ifndef APP_FEATURES_POLLINGTABSFEATURE_H
#define APP_FEATURES_POLLINGTABSFEATURE_H

#include <functional>
#include <optional>

#include <QPoint>
#include <QString>

#include "app/features/devicewindows/devicewindowsfeature.h"
#include "app/presentation/controllers/contextmenu/calibrationmenucontroller.h"
#include "app/presentation/controllers/contextmenu/workmenucontroller.h"
#include "app/ui/services/tempcompchartservice.h"
#include "workflow/workflowtypes.h"

class QTableWidget;
class QWidget;

namespace app::features
{
class PollingTabsFeature
{
public:
    struct ShowWorkMenuContext
    {
        int row = -1;
        int pollBaseAddress = 1;
        int workDeviceCount = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        bool allowResetCalibration = false;
        bool allowResetCounters = false;
        bool allowResetLifetime = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<std::optional<uint>(int)> serialAt;
        app::features::devicewindows::DeviceWindowsFeature::SystemInfoDataReader dataAt;
        app::features::devicewindows::DeviceWindowsFeature::CapabilitiesReader capabilitiesAt;
        app::features::devicewindows::DeviceWindowsFeature::ProtocolNameReader protocolNameAt;
        std::function<void(int)> onShowTempCompChart;
        app::features::devicewindows::DeviceWindowsFeature::SystemInfoActionHandler onSystemInfoAction;
        std::function<void(uint)> onResetDevice;
    };

    struct ShowCalibrationMenuContext
    {
        int row = -1;
        int pollBaseAddress = 1;
        int workDeviceCount = 0;
        int currentGasMix = 0;
        int gasMix2Value = 1;
        int gasMix3Value = 2;
        int coSensorTypeFlag = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        bool allowResetCalibration = false;
        bool allowResetCounters = false;
        bool allowResetLifetime = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<std::optional<uint>(int)> serialAt;
        app::features::devicewindows::DeviceWindowsFeature::SystemInfoDataReader dataAt;
        app::features::devicewindows::DeviceWindowsFeature::CapabilitiesReader capabilitiesAt;
        app::features::devicewindows::DeviceWindowsFeature::ProtocolNameReader protocolNameAt;
        std::function<std::optional<int>(int)> sensorTypeAt;
        std::function<void(int)> onShowTempCompChart;
        std::function<void()> onCalibrateCurrentPgs;
        app::features::devicewindows::DeviceWindowsFeature::SystemInfoActionHandler onSystemInfoAction;
        std::function<void(uint)> onResetCalibration;
        std::function<void(uint)> onResetDevice;
    };

    struct OpenTrendWindowContext
    {
        int row = -1;
        int workDeviceCount = 0;
        int pollBaseAddress = 1;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> resultAt;
    };

    struct AppendTrendSampleContext
    {
        app::features::devicewindows::DeviceWindowsFeature* deviceWindowsFeature = nullptr;
        QWidget* parent = nullptr;
        bool portOpen = false;
        int absoluteAddr = -1;
        QString protocolName;
        const protocol::model::SgitemData* data = nullptr;
        device::DeviceCapabilities capabilities;
    };

    struct SystemInfoActionHandlerContext
    {
        std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
        std::function<void(int, const QString&, bool)> emitDataSent;
        std::function<bool(const QString&)> hasAccess;
        app::features::devicewindows::DeviceWindowsFeature::SystemInfoDataReader dataAt;
        std::function<void(app::workflow::Mode, uint32_t)> enqueueLoading;
        QWidget* fallbackParent = nullptr;
    };

    void ShowWorkContextMenu(const ShowWorkMenuContext& context);
    void ShowCalibrationContextMenu(const ShowCalibrationMenuContext& context);
    void OpenTrendWindowForRow(const OpenTrendWindowContext& context);
    void ShowTempCompChart(const app::ui::services::TempCompChartService::Context& context);
    void AppendTrendSample(const AppendTrendSampleContext& context);
    void SyncSystemInfoPermissions(const app::features::devicewindows::DeviceWindowsFeature::SyncSystemInfoPermissionsContext& context);
    void ClearSystemInfoWindow(int absoluteAddr);
    void CloseAllWindows();
    app::features::devicewindows::DeviceWindowsFeature::SystemInfoActionHandler MakeSystemInfoActionHandler(
        const SystemInfoActionHandlerContext& context) const;

private:
    app::features::devicewindows::DeviceWindowsFeature deviceWindowsFeature_;
    app::presentation::controllers::WorkMenuController workMenuController_;
    app::presentation::controllers::CalibrationMenuController calibrationMenuController_;
    app::ui::services::TempCompChartService tempCompChartService_;
};
} // namespace app::features

#endif // APP_FEATURES_POLLINGTABSFEATURE_H
