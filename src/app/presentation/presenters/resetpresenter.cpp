#include "app/presentation/presenters/resetpresenter.h"

#include <QCoreApplication>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
void ResetPresenter::TickResetDevice(ResetDeviceContext& context) const
{
    const int index = static_cast<int>(context.workflow.deviceAddr) - context.baseAddr;
    auto failAndFinish = [&]() {
        context.onDataSent(app::core::utf8::u8s(u8"Ошибка сброса датчика %1").arg(context.workflow.deviceAddr), false);
        context.onEndSending();
        context.workflow.resetResetStates();
        context.workflow.resetWaitConnectState();
        if (context.delayPollingResume)
            context.delayPollingResume();
        context.workflow.resumePolling();
    };

    if (index < 0 || index >= context.sessionCount)
    {
        failAndFinish();
        return;
    }

    auto& resetState = context.workflow.state.resetDeviceState;
    auto& waitTicks = context.workflow.state.resetDeviceWaitTicks;
    const auto state = context.getState(index);

    if (resetState == 0)
    {
        if (state.Busy)
        {
            if (++waitTicks > context.timeoutTicks)
                failAndFinish();
            return;
        }

        context.disconnectSession(index);
        context.resetDevice(index);
        resetState = 1;
        waitTicks = 0;
        context.setPendingStatus(app::core::utf8::u8s(u8"Адресный сброс датчика %1").arg(context.workflow.deviceAddr));
        return;
    }

    if (state.Busy)
    {
        if (++waitTicks > context.timeoutTicks)
            failAndFinish();
        return;
    }

    context.onDataSent(app::core::utf8::u8s(u8"Сброс датчика %1").arg(context.workflow.deviceAddr), true);
    context.onEndSending();
    context.workflow.resetResetStates();
    context.workflow.resetWaitConnectState();
    if (context.delayPollingResume)
        context.delayPollingResume();
    context.workflow.resumePolling();
}

void ResetPresenter::TickResetCalibration(ResetCalibrationContext& context) const
{
    if (context.workflow.deviceAddr >= static_cast<uint32_t>(context.sessionCount))
    {
        if (context.verifyData)
            context.verifyData(false);
        if (context.releaseExclusiveWriteWindow)
            context.releaseExclusiveWriteWindow();
        context.workflow.resetResetStates();
        context.workflow.resumePollingFromStart();
        return;
    }

    auto& resetState = context.workflow.state.resetCalibrationState;
    auto& waitTicks = context.workflow.state.resetCalibrationWaitTicks;
    const int targetIndex = static_cast<int>(context.workflow.deviceAddr);

    if (resetState == 0)
    {
        for (int i = 0; i < context.sessionCount; ++i)
        {
            if (i == targetIndex)
                continue;
            if (context.disconnectSession)
                context.disconnectSession(i);
        }
        resetState = 1;
        waitTicks = 0;
        if (context.refreshActionButtons)
            context.refreshActionButtons();
        return;
    }

    if (resetState == 1)
    {
        const auto state = context.getState(targetIndex);
        if (state.Busy || !context.isBusIdle())
        {
            if (++waitTicks > context.drainTicks)
            {
                if (context.verifyData)
                    context.verifyData(false);
                if (context.releaseExclusiveWriteWindow)
                    context.releaseExclusiveWriteWindow();
                context.workflow.resetResetStates();
                context.workflow.resumePollingFromStart();
            }
            if (context.refreshActionButtons)
                context.refreshActionButtons();
            return;
        }

        resetState = 0;
        waitTicks = 0;
        context.workflow.resetWaitWriteState();
        if (context.setPendingStatus)
        {
            context.setPendingStatus(
                app::core::utf8::u8s(u8"Сброс градуировки датчика %1")
                    .arg(context.workflow.deviceAddr));
        }
        if (context.resetCalibration)
            context.resetCalibration(targetIndex);
        context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
    }
}
} // namespace app::presentation::presenters



