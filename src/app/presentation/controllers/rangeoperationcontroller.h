#ifndef APP_UI_CONTROLLERS_RANGEOPERATIONCONTROLLER_H
#define APP_UI_CONTROLLERS_RANGEOPERATIONCONTROLLER_H

#include <functional>
#include "workflow/workflowtypes.h"

namespace app::ui::controllers
{
class RangeOperationController
{
public:
    struct Context
    {
        app::workflow::Mode mode = app::workflow::Mode::NOP;
        int addr = 0;
        std::function<void(int)> onResetDevice;
        std::function<void(int)> onWriteTempData;
        std::function<void()> onResetCalibration;
        std::function<void()> onResetCounters;
        std::function<void()> onResetLifetime;
        std::function<void()> onWaitWriteOk;
        std::function<void()> onWriteCalib;
        std::function<void(int)> onWriteCalibAll;
        std::function<void()> onResetAllDevices;
    };

    bool Dispatch(const Context& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_RANGEOPERATIONCONTROLLER_H
