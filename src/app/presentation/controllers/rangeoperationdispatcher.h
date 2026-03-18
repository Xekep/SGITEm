#ifndef APP_UI_CONTROLLERS_RANGEOPERATIONDISPATCHER_H
#define APP_UI_CONTROLLERS_RANGEOPERATIONDISPATCHER_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include "workflow/workflowtypes.h"

namespace app::presentation::controllers
{
class RangeOperationDispatcher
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
        std::function<void()> onWriteCalibAll;
        std::function<void()> onResetAllDevices;
    };

    void Dispatch(const Context& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_RANGEOPERATIONDISPATCHER_H



