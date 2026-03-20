#ifndef APP_UI_PRESENTERS_POLLING_POLLPRESENTER_H
#define APP_UI_PRESENTERS_POLLING_POLLPRESENTER_H

#include <functional>
#include <memory>
#include <QVector>
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "protocol/model/sgitempayload.h"
#include "device/devicesession.h"

namespace app::presentation::polling
{
class PollPresenter
{
public:
    struct Context
    {
        app::workflow::WorkflowController& workflow;
        app::presentation::polling::PollCadenceController& pollCadenceController;
        const QVector<int>& excluded;
        int activeDeviceCount = 0;
        int activeMaxIndex = 0;
        int baseAddr = 0;
        bool legacyFallbackEnabled = true;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> connectDevice;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> getResult;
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
        std::function<void(int, const protocol::model::SgitemData&, const device::DeviceCapabilities&, bool)> onDataSuccess;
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
} // namespace app::presentation::polling

#endif // APP_UI_PRESENTERS_POLLING_POLLPRESENTER_H






