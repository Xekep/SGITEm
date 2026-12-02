#include "app/presentation/presenters/resetpresenter.h"

#include <QCoreApplication>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
void ResetPresenter::TickResetDevice(ResetDeviceContext& context) const
{
    using Progress = app::workflow::AddressedResetProgress;
    using Phase = Progress::Phase;
    auto* progress = context.workflow.activeRangeProgress<Progress>();
    if (progress == nullptr)
        return;

    const auto address = progress->address;
    auto finish = [&](const QString& text, bool sent) {
        context.onDataSent(text.arg(address.value), sent);
        context.onEndSending();
        context.workflow.resetWaitConnectState();
        if (context.delayPollingResume)
            context.delayPollingResume();
        context.workflow.resumePolling();
    };

    const auto errorText = app::core::utf8::u8s(u8"Ошибка отправки команды сброса датчику %1");
    if (!address.isValid() || context.baseAddr < 1 || address.value < context.baseAddr)
    {
        finish(errorText, false);
        return;
    }
    const int index = address.value - context.baseAddr;
    if (index >= context.sessionCount ||
        (progress->sendingSession && progress->sendingSession->value != index))
    {
        finish(errorText, false);
        return;
    }

    const auto state = context.getState(index);

    if (progress->phase == Phase::Prepare)
    {
        if (state.Busy)
        {
            if (++progress->waitTicks > context.timeoutTicks)
                finish(errorText, false);
            return;
        }

        context.resetDevice(index, static_cast<uint8_t>(address.value));
        progress->sendingSession = app::workflow::SessionIndex{index};
        progress->phase = Phase::Sending;
        progress->waitTicks = 0;
        context.setPendingStatus(app::core::utf8::u8s(u8"Адресный сброс датчика %1").arg(address.value));
        return;
    }

    if (state.Busy)
    {
        if (++progress->waitTicks > context.timeoutTicks)
            finish(errorText, false);
        return;
    }

    switch (state.lastWriteResult)
    {
    case domain::DeviceOpResult::Sent:
        finish(app::core::utf8::u8s(u8"Команда сброса отправлена датчику %1"), true);
        break;
    case domain::DeviceOpResult::Unsupported:
        finish(app::core::utf8::u8s(u8"Адресный сброс недоступен для датчика %1"), false);
        break;
    default:
        finish(errorText, false);
        break;
    }
}

void ResetPresenter::TickResetCalibration(ResetCalibrationContext& context) const
{
    using Progress = app::workflow::CalibrationResetProgress;
    using Phase = Progress::Phase;
    auto* progress = context.workflow.activeRangeProgress<Progress>();
    if (progress == nullptr)
        return;

    const int targetIndex = progress->target.index.value;
    if (targetIndex < 0 || targetIndex >= context.sessionCount)
    {
        if (context.verifyData)
            context.verifyData(false);
        if (context.releaseExclusiveWriteWindow)
            context.releaseExclusiveWriteWindow();
        context.workflow.resumePollingFromStart();
        return;
    }

    if (progress->phase == Phase::Prepare)
    {
        for (int i = 0; i < context.sessionCount; ++i)
        {
            if (i == targetIndex)
                continue;
            if (context.disconnectSession)
                context.disconnectSession(i);
        }
        progress->phase = Phase::Draining;
        progress->waitTicks = 0;
        if (context.refreshActionButtons)
            context.refreshActionButtons();
        return;
    }

    if (progress->phase == Phase::Draining)
    {
        const auto state = context.getState(targetIndex);
        if (state.Busy || !context.isBusIdle())
        {
            if (++progress->waitTicks > context.drainTicks)
            {
                if (context.verifyData)
                    context.verifyData(false);
                if (context.releaseExclusiveWriteWindow)
                    context.releaseExclusiveWriteWindow();
                context.workflow.resumePollingFromStart();
            }
            if (context.refreshActionButtons)
                context.refreshActionButtons();
            return;
        }

        if (context.setPendingStatus)
        {
            context.setPendingStatus(
                app::core::utf8::u8s(u8"Сброс градуировки датчика %1")
                    .arg(progress->target.address.value));
        }
        if (context.resetCalibration)
            context.resetCalibration(targetIndex);
        context.workflow.startWriteConfirmation();
    }
}
} // namespace app::presentation::presenters



