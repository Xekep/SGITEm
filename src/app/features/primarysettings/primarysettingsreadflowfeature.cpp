#include "app/features/primarysettings/primarysettingsreadflowfeature.h"

#include <utility>

namespace app::features::primarysettings
{
namespace
{
constexpr int kReadAttempts = 25;
constexpr int kReadRetryMs = 80;
}

PrimarySettingsReadFlowFeature::PrimarySettingsReadFlowFeature()
{
    retryTimer_.setSingleShot(true);
    retryTimer_.setInterval(kReadRetryMs);
    QObject::connect(&retryTimer_, &QTimer::timeout, &retryTimer_, [this]() { Tick(); });
}

void PrimarySettingsReadFlowFeature::Bind(device::IDeviceSession& session, Hooks hooks)
{
    session_ = &session;
    hooks_ = std::move(hooks);
}

void PrimarySettingsReadFlowFeature::Start(int targetAddress)
{
    if (!session_)
        return;

    retryTimer_.stop();
    targetAddress_ = targetAddress;
    attemptsLeft_ = kReadAttempts;
    ioIssued_ = false;
    if (targetAddress_ < 0)
    {
        Fail(Failure::InvalidAddress);
        return;
    }

    hooks_.setReadInProgress(true);
    Tick();
}

void PrimarySettingsReadFlowFeature::Cancel()
{
    retryTimer_.stop();
    ioIssued_ = false;
    if (session_)
    {
        hooks_.setReadInProgress(false);
        hooks_.releaseBus();
    }
}

void PrimarySettingsReadFlowFeature::Fail(Failure reason)
{
    const int address = targetAddress_;
    Cancel();
    hooks_.onFailure(address, reason);
}

void PrimarySettingsReadFlowFeature::Tick()
{
    if (!hooks_.tabIsCurrent())
    {
        Cancel();
        return;
    }

    if (hooks_.acquireBus())
    {
        const auto snapshot = session_->Snapshot();
        const bool ready = snapshot.state.Connected && !snapshot.state.Busy &&
                           snapshot.state.NoError && snapshot.data && ioIssued_;
        if (ready)
        {
            hooks_.onReadReady(snapshot);
            Cancel();
            return;
        }

        if (attemptsLeft_ > 0 && !snapshot.state.Busy)
        {
            const bool sameAddress = targetAddress_ != 0 && snapshot.data && snapshot.data->Nnum == targetAddress_;
            const bool needsConnect = ioIssued_ ? !snapshot.state.Connected && targetAddress_ != 0
                                                : !snapshot.state.Connected || !sameAddress;
            hooks_.pulseTx();
            if (needsConnect)
                session_->Connect(static_cast<uint8_t>(targetAddress_));
            else
                session_->GetData();
            ioIssued_ = true;
        }
    }

    if (attemptsLeft_ == 0)
    {
        Fail(Failure::Timeout);
        return;
    }
    --attemptsLeft_;
    retryTimer_.start();
}
} // namespace app::features::primarysettings
