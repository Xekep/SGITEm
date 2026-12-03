#ifndef APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H
#define APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H

#include <functional>
#include <optional>

#include <QPoint>

class QTableWidget;
class QWidget;

namespace app::presentation::controllers
{
class MenuCoordinator
{
public:
    struct WorkContext
    {
        int row = -1;
        int pollBaseAddress = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<std::optional<uint>(int)> serialAt;
        std::function<void(int)> onShowTempCompChart;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
        std::function<void()> onDiscovery;
    };

    struct CalibrationContext
    {
        int row = -1;
        int pollBaseAddress = 1;
        int currentGasMix = 0;
        int gasMix2Value = 1;
        int gasMix3Value = 2;
        int coSensorTypeFlag = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<void(int)> onEnsureRowSelected;
        std::function<std::optional<uint>(int)> serialAt;
        std::function<std::optional<int>(int)> sensorTypeAt;
        std::function<void(int)> onShowTempCompChart;
        std::function<void()> onCalibrateCurrentPgs;
        std::function<void(uint)> onResetCalibration;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
        std::function<void()> onDiscovery;
    };

    bool HandleWork(const WorkContext& context) const;
    bool HandleCalibration(const CalibrationContext& context) const;

private:
    static std::optional<uint> ResolveSerial(const WorkContext& context);
    static std::optional<uint> ResolveSerial(const CalibrationContext& context);
    static std::optional<int> ResolveSensorType(const CalibrationContext& context);
    int ResolvePgsNumber(const CalibrationContext& context) const;
    bool ShouldShowCalibrateByPgs(const CalibrationContext& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H
