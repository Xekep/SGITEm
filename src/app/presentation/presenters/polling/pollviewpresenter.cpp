#include "app/presentation/presenters/polling/pollviewpresenter.h"

#include "app/presentation/presenters/devicetablepresenter.h"

namespace app::presentation::presenters
{
void PollViewPresenter::ApplySuccess(const SuccessContext& context) const
{
    const int absoluteAddr = context.baseAddr + context.index;
    context.setNoReplyFlag(context.index, false);
    context.onExternalData(absoluteAddr, context.data, context.capabilities);

    const bool markTempCompInvalid =
        context.isCalibrationTab &&
        !context.deprecatedProtocol &&
        context.data.Type.SensorType == FLAG_CH4_TYPE &&
        context.hasTempCompAccess &&
        !context.tempCompTableOk;

    app::presentation::presenters::DeviceTablePresenter::ApplyPollingSuccess(
        context.activeTable,
        context.index,
        absoluteAddr,
        context.data,
        context.deprecatedProtocol,
        markTempCompInvalid,
        context.isWorkTab);

    auto* otherTable = (context.activeTable == context.workTable) ? context.calibrationTable : context.workTable;
    if (otherTable != nullptr)
    {
        const bool otherIsWork = otherTable == context.workTable;
        const bool otherMarkTempCompInvalid =
            !otherIsWork &&
            !context.deprecatedProtocol &&
            context.data.Type.SensorType == FLAG_CH4_TYPE &&
            context.hasTempCompAccess &&
            !context.tempCompTableOk;

        app::presentation::presenters::DeviceTablePresenter::ApplyPollingSuccess(
            otherTable,
            context.index,
            absoluteAddr,
            context.data,
            context.deprecatedProtocol,
            otherMarkTempCompInvalid,
            otherIsWork);
    }

    context.onResponseOk();
}

void PollViewPresenter::ApplyNoReply(const NoReplyContext& context) const
{
    const int absoluteAddr = context.baseAddr + context.index;
    context.setNoReplyFlag(context.index, true);
    context.onClearExternalData(absoluteAddr);

    app::presentation::presenters::DeviceTablePresenter::ApplyPollingNoReply(
        context.activeTable, context.index, absoluteAddr);

    auto* otherTable = (context.activeTable == context.workTable) ? context.calibrationTable : context.workTable;
    if (otherTable != nullptr)
    {
        app::presentation::presenters::DeviceTablePresenter::ApplyPollingNoReply(
            otherTable, context.index, absoluteAddr);
    }

    context.onResponseNoReply();
}

void PollViewPresenter::ApplyAfterResponse(const AfterResponseContext& context) const
{
    if (context.isCalibrationTab)
        context.onCalibrationRefresh();
    context.onClearQueryStatus();
}
} // namespace app::presentation::presenters


