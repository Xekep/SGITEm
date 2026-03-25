#ifndef APP_UI_CONTROLLERS_CONTEXTMENU_CALIBRATIONMENUCONTROLLER_H
#define APP_UI_CONTROLLERS_CONTEXTMENU_CALIBRATIONMENUCONTROLLER_H

#include <functional>
#include <optional>

#include <QPoint>

class QWidget;
class QTableWidget;

#include "app/presentation/controllers/contextmenu/menucoordinator.h"

namespace app::presentation::controllers
{
class CalibrationMenuController
{
public:
    struct Context
    {
        int row = -1;
        int pollBaseAddress = 1;
        int currentGasMix = 0;
        int gasMix2Value = 1;
        int gasMix3Value = 2;
        int coSensorTypeFlag = 1;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
        std::function<bool(int)> isExcluded;
        std::function<bool(int)> isConnected;
        std::function<void(int)> ensureRowSelected;
        std::function<std::optional<uint>(int)> serialAt;
        std::function<std::optional<int>(int)> sensorTypeAt;
        std::function<void(int)> onShowTempCompChart;
        std::function<void()> onCalibrateCurrentPgs;
        std::function<void(uint)> onResetCalibration;
        std::function<void(int)> onShowSystemInfo;
        std::function<void(uint)> onResetDevice;
    };

    bool Handle(const Context& context) const;

private:
    MenuCoordinator menuCoordinator;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_CONTEXTMENU_CALIBRATIONMENUCONTROLLER_H




