#ifndef APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H
#define APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H

#include <functional>

#include <QPoint>
#include <QTableWidget>

namespace app::presentation::controllers
{
class MenuCoordinator
{
public:
    struct WorkContext
    {
        int row = 0;
        int pollBaseAddress = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        uint serial = 0;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<void(int)> onShowTempCompChart;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
    };

    struct CalibrationContext
    {
        int row = 0;
        int pollBaseAddress = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        uint serial = 0;
        int sensorType = 0;
        int currentGasMix = 0;
        int gasMix2Value = 1;
        int gasMix3Value = 2;
        int coSensorTypeFlag = 0;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<void(int)> onEnsureRowSelected;
        std::function<void(int)> onShowTempCompChart;
        std::function<void()> onCalibrateCurrentPgs;
        std::function<void(uint)> onResetCalibration;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
    };

    void HandleWork(const WorkContext& context, QWidget* parent) const;
    void HandleCalibration(const CalibrationContext& context, QWidget* parent) const;

private:
    int resolvePgsNumber(const CalibrationContext& context) const;
    bool shouldShowCalibrateByPgs(const CalibrationContext& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_CONTEXTMENU_MENUCOORDINATOR_H



