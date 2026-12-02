#ifndef APP_UI_CONTROLLERS_POLLING_POLLENGINECONTROLLER_H
#define APP_UI_CONTROLLERS_POLLING_POLLENGINECONTROLLER_H

#include <functional>
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/presenters/operationqueuepresenter.h"

namespace app::presentation::polling
{
class PollEngineController
{
public:
    struct SettingsContext
    {
        bool portOpen = false;
        bool settingsTabActive = false;
        int sessionIndex = -1;
        int addr = 0;
        bool writeStarted = false;
        app::workflow::WorkflowController& workflow;
        app::presentation::controllers::OperationQueueController& operationQueue;
        app::presentation::presenters::OperationQueuePresenter& operationQueuePresenter;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(int, int)> runSettingsFlow;
        std::function<void()> onPortUnavailable;
        std::function<void()> refreshActionButtons;
    };

    struct RangeContext
    {
        bool portOpen = false;
        bool pollingTabActive = false;
        app::workflow::WorkflowController& workflow;
        app::presentation::controllers::OperationQueueController& operationQueue;
        app::presentation::presenters::OperationQueuePresenter& operationQueuePresenter;
        app::presentation::polling::PollCadenceController& pollCadenceController;
        std::function<void()> runPollingFlow;
        std::function<void()> runNonPollingFlow;
        std::function<void()> refreshActionButtons;
    };

    void TickSettings(SettingsContext& context) const;
    void TickRange(RangeContext& context) const;
};
} // namespace app::presentation::polling

#endif // APP_UI_CONTROLLERS_POLLING_POLLENGINECONTROLLER_H




