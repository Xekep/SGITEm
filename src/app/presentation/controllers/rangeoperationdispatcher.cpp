#include "app/presentation/controllers/rangeoperationdispatcher.h"

namespace app::presentation::controllers
{
void RangeOperationDispatcher::Dispatch(const Context& context) const
{
    switch (context.mode)
    {
    case app::workflow::Mode::ResetDevice:
        if (context.onResetDevice) context.onResetDevice(context.addr);
        break;
    case app::workflow::Mode::WriteTempData:
        if (context.onWriteTempData) context.onWriteTempData(context.addr);
        break;
    case app::workflow::Mode::ResetCalibration:
        if (context.onResetCalibration) context.onResetCalibration();
        break;
    case app::workflow::Mode::ResetCounters:
        if (context.onResetCounters) context.onResetCounters();
        break;
    case app::workflow::Mode::ResetTempData:
        if (context.onResetLifetime) context.onResetLifetime();
        break;
    case app::workflow::Mode::WaitWriteOk:
        if (context.onWaitWriteOk) context.onWaitWriteOk();
        break;
    case app::workflow::Mode::WriteCalib:
        if (context.onWriteCalib) context.onWriteCalib();
        break;
    case app::workflow::Mode::WriteCalibAll:
        if (context.onWriteCalibAll) context.onWriteCalibAll();
        break;
    case app::workflow::Mode::ResetAllDevices:
        if (context.onResetAllDevices) context.onResetAllDevices();
        break;
    default:
        break;
    }
}
} // namespace app::presentation::controllers


