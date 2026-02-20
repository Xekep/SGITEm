#include "app/presentation/controllers/rangeoperationcontroller.h"

namespace app::ui::controllers
{
bool RangeOperationController::Dispatch(const Context& context) const
{
    switch (context.mode)
    {
    case app::workflow::Mode::ResetDevice:
        if (context.onResetDevice)
            context.onResetDevice(context.addr);
        return true;
    case app::workflow::Mode::WriteTempData:
        if (context.onWriteTempData)
            context.onWriteTempData(context.addr);
        return true;
    case app::workflow::Mode::ResetCalibration:
        if (context.onResetCalibration)
            context.onResetCalibration();
        return true;
    case app::workflow::Mode::ResetCounters:
        if (context.onResetCounters)
            context.onResetCounters();
        return true;
    case app::workflow::Mode::ResetTempData:
        if (context.onResetLifetime)
            context.onResetLifetime();
        return true;
    case app::workflow::Mode::WaitWriteOk:
        if (context.onWaitWriteOk)
            context.onWaitWriteOk();
        return true;
    case app::workflow::Mode::WriteCalib:
        if (context.onWriteCalib)
            context.onWriteCalib();
        return true;
    case app::workflow::Mode::WriteCalibAll:
        if (context.onWriteCalibAll)
            context.onWriteCalibAll(context.addr);
        return true;
    case app::workflow::Mode::ResetAllDevices:
        if (context.onResetAllDevices)
            context.onResetAllDevices();
        return true;
    default:
        return false;
    }
}
} // namespace app::ui::controllers
