#ifndef APP_UI_PRESENTERS_RESETPRESENTER_H
#define APP_UI_PRESENTERS_RESETPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>
#include <QString>

#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"

namespace app::presentation::presenters
{
class ResetPresenter
{
public:
    struct ResetDeviceContext
    {
        app::workflow::WorkflowController& workflow;
        int baseAddr = 0;
        int sessionCount = 0;
        int timeoutTicks = 0;
        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> disconnectSession;
        std::function<void(int)> resetDevice;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void()> delayPollingResume;
    };

    struct ResetCalibrationContext
    {
        app::workflow::WorkflowController& workflow;
        int sessionCount = 0;
        int drainTicks = 0;
        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> disconnectSession;
        std::function<bool()> isBusIdle;
        std::function<void(int)> resetCalibration;
        std::function<void(bool)> verifyData;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void()> refreshActionButtons;
        std::function<void(const QString&)> setPendingStatus;
    };

    void TickResetDevice(ResetDeviceContext& context) const;
    void TickResetCalibration(ResetCalibrationContext& context) const;
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_RESETPRESENTER_H



