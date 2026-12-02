#ifndef APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H
#define APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H

#include <functional>

#include <QTimer>

#include "device/devicesession.h"
#include "device/devicesnapshot.h"

namespace app::features::primarysettings
{
class PrimarySettingsReadFlowFeature
{
public:
    enum class Failure
    {
        InvalidAddress,
        Timeout
    };

    struct Hooks
    {
        std::function<bool()> tabIsCurrent;
        std::function<bool()> acquireBus;
        std::function<void()> releaseBus;
        std::function<void(bool)> setReadInProgress;
        std::function<void()> pulseTx;
        std::function<void(int, Failure)> onFailure;
        std::function<void(const device::DeviceSnapshot&)> onReadReady;
    };

    PrimarySettingsReadFlowFeature();
    void Bind(device::IDeviceSession& session, Hooks hooks);
    void Start(int targetAddress);
    void Cancel();

private:
    void Tick();
    void Fail(Failure reason);

    device::IDeviceSession* session_ = nullptr;
    Hooks hooks_;
    QTimer retryTimer_;
    int targetAddress_ = 0;
    int attemptsLeft_ = 0;
    bool ioIssued_ = false;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H
