#ifndef POLLINGPRESENTER_H
#define POLLINGPRESENTER_H

#include <functional>
#include <memory>
#include <QVector>
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/devicepollingcontroller.h"
#include "domain/sgitemdata.h"
#include "device/devicesession.h"

namespace app::ui::presenters
{
class PollingPresenter
{
public:
    struct Context
    {
        app::workflow::WorkflowController& workflow;
        app::ui::controllers::DevicePollingController& pollingController;
        const QVector<int>& excluded;
        int activeDeviceCount = 0;
        int activeMaxIndex = 0;
        int baseAddr = 0;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> connectDevice;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<domain::SgitemData>(int)> getResult;
        std::function<device::DeviceCapabilities(int)> getCapabilities;
        std::function<bool(int)> isDeprecatedProtocol;

        std::function<void()> onBusy;
        std::function<void()> onAllExcluded;
        std::function<bool(int)> isStaleRow;
        std::function<bool(int)> shouldDeferPoll;
        std::function<void(int)> onPollDeferred;
        std::function<void(int)> onBeforeSend;
        std::function<void(int)> onConnectIssued;
        std::function<void(int)> onRequestIssued;
        std::function<void(int, const domain::SgitemData&, const device::DeviceCapabilities&, bool)> onDataSuccess;
        std::function<void(int)> onTransientNoReply;
        std::function<void(int)> onNoReply;
        std::function<void(int)> onAfterResponse;
    };

    bool Tick(Context& context) const;

private:
    void HandleWaitConnect(Context& context) const;
    void HandleSendRequestData(Context& context) const;
    void HandleWaitResponse(Context& context) const;
};
} // namespace app::ui::presenters

#endif // POLLINGPRESENTER_H

