#include "app/features/primarysettings/primarysettingsreadflowfeature.h"

#include <QTimer>

namespace app::features::primarysettings
{
void PrimarySettingsReadFlowFeature::Start(const StartContext& context)
{
    ++requestSeq_;
    ioIssued_ = false;

    if (context.targetAddr < 0)
    {
        Cancel(context.control);
        if (context.onTargetAddrInvalid)
            context.onTargetAddrInvalid(context.targetAddr);
        return;
    }

    if (context.control.setReadInProgress)
        context.control.setReadInProgress(true);

    Tick(context, requestSeq_, context.maxAttempts);
}

void PrimarySettingsReadFlowFeature::Cancel(const ControlContext& context)
{
    ++requestSeq_;
    ioIssued_ = false;
    if (context.setReadInProgress)
        context.setReadInProgress(false);
    if (context.releaseExclusiveWriteWindow)
        context.releaseExclusiveWriteWindow();
}

void PrimarySettingsReadFlowFeature::Finish(const ControlContext& context)
{
    Cancel(context);
}

void PrimarySettingsReadFlowFeature::Tick(StartContext context, int requestId, int attemptsLeft)
{
    if (requestId != requestSeq_)
        return;

    if (!context.currentTabIndex || context.currentTabIndex() != context.settingsTabIndex)
    {
        Cancel(context.control);
        return;
    }

    if (context.sessionIndex < 0 || context.sessionIndex >= context.sessionCount)
    {
        Cancel(context.control);
        return;
    }

    if (!context.ensureExclusiveWriteWindow(context.sessionIndex))
    {
        if (attemptsLeft <= 0)
        {
            Cancel(context.control);
            if (context.onVerifyFailed)
                context.onVerifyFailed();
            if (context.onNoReply)
                context.onNoReply(context.targetAddr);
            return;
        }

        QTimer::singleShot(context.retryDelayMs, context.owner, [this, context, requestId, attemptsLeft]() mutable {
            Tick(std::move(context), requestId, attemptsLeft - 1);
        });
        return;
    }

    auto* session = context.sessionAt(context.sessionIndex);
    if (session == nullptr)
    {
        Cancel(context.control);
        return;
    }

    const auto snapshot = session->Snapshot();
    const bool sameAddressSnapshot = (context.targetAddr == 0)
        ? false
        : (snapshot.data != nullptr && snapshot.data->Nnum == context.targetAddr);
    const bool ready = snapshot.state.Connected &&
                       !snapshot.state.Busy &&
                       snapshot.state.NoError &&
                       snapshot.data != nullptr &&
                       ioIssued_;
    if (ready)
    {
        if (!context.onReadReady(snapshot))
            Cancel(context.control);
        return;
    }

    if (attemptsLeft <= 0)
    {
        Cancel(context.control);
        if (context.onVerifyFailed)
            context.onVerifyFailed();
        if (context.onNoReply)
            context.onNoReply(context.targetAddr);
        return;
    }

    if (snapshot.state.Busy)
    {
        // Wait until connect/read settles before sending the next step.
    }
    else if (!ioIssued_)
    {
        if (context.pulseTx)
            context.pulseTx();
        if (!snapshot.state.Connected || !sameAddressSnapshot)
            session->Connect(static_cast<uint8_t>(context.targetAddr));
        else
            session->GetData();
        ioIssued_ = true;
    }
    else if (!snapshot.state.Connected && context.targetAddr != 0)
    {
        if (context.pulseTx)
            context.pulseTx();
        session->Connect(static_cast<uint8_t>(context.targetAddr));
    }
    else
    {
        if (context.pulseTx)
            context.pulseTx();
        session->GetData();
    }

    QTimer::singleShot(context.retryDelayMs, context.owner, [this, context, requestId, attemptsLeft]() mutable {
        Tick(std::move(context), requestId, attemptsLeft - 1);
    });
}
} // namespace app::features::primarysettings
