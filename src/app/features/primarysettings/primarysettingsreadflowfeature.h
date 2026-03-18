#ifndef APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H
#define APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H

#include <functional>

#include <QObject>

#include "device/devicesession.h"
#include "device/devicesnapshot.h"

namespace app::features::primarysettings
{
class PrimarySettingsReadFlowFeature
{
public:
    struct ControlContext
    {
        std::function<void(bool)> setReadInProgress;
        std::function<void()> releaseExclusiveWriteWindow;
    };

    struct StartContext
    {
        QObject* owner = nullptr;
        int settingsTabIndex = 0;
        int sessionIndex = 0;
        int sessionCount = 0;
        int targetAddr = 0;
        int maxAttempts = 0;
        int retryDelayMs = 0;

        std::function<int()> currentTabIndex;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<device::IDeviceSession*(int)> sessionAt;
        std::function<void()> pulseTx;
        std::function<void()> onVerifyFailed;
        std::function<void(int)> onTargetAddrInvalid;
        std::function<void(int)> onNoReply;
        std::function<bool(const device::DeviceSnapshot&)> onReadReady;
        ControlContext control;
    };

    void Start(const StartContext& context);
    void Cancel(const ControlContext& context);
    void Finish(const ControlContext& context);

private:
    void Tick(StartContext context, int requestId, int attemptsLeft);

    int requestSeq_ = 0;
    bool ioIssued_ = false;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSREADFLOWFEATURE_H
