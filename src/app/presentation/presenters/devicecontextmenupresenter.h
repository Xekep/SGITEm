#ifndef APP_UI_PRESENTERS_DEVICECONTEXTMENUPRESENTER_H
#define APP_UI_PRESENTERS_DEVICECONTEXTMENUPRESENTER_H

#include <optional>

class QPoint;
class QWidget;
class QTableWidget;

namespace app::presentation::presenters
{
class DeviceContextMenuPresenter
{
public:
    enum class WorkAction
    {
        ShowTempCompChart,
        ShowSystemInfo,
        ResetDevice
    };

    struct WorkMenuContext
    {
        unsigned int serial = 0;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
    };

    enum class CalibrationAction
    {
        ShowTempCompChart,
        CalibrateCurrentPgs,
        ResetCalibration,
        ShowSystemInfo,
        ResetDevice
    };

    struct CalibrationMenuContext
    {
        unsigned int serial = 0;
        int pgsNumber = 1;
        bool showCalibrateByPgs = true;
        bool canShowTempCompChart = false;
        bool canShowSystemInfo = false;
    };

    static std::optional<WorkAction> ShowWorkMenu(QWidget* parent,
                                                  QTableWidget* table,
                                                  const QPoint& localPos,
                                                  const WorkMenuContext& context);

    static std::optional<CalibrationAction> ShowCalibrationMenu(QWidget* parent,
                                                                QTableWidget* table,
                                                                const QPoint& localPos,
                                                                const CalibrationMenuContext& context);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_DEVICECONTEXTMENUPRESENTER_H



