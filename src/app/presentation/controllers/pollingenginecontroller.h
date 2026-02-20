#ifndef APP_UI_CONTROLLERS_POLLINGENGINECONTROLLER_H
#define APP_UI_CONTROLLERS_POLLINGENGINECONTROLLER_H

#include <functional>
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/devicepollingcontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/presenters/operationqueuepresenter.h"

namespace app::ui::controllers
{
class PollingEngineController
{
public:
    struct SettingsContext
    {
        bool portOpen = false;
        bool settingsTabActive = false;
        int sessionIndex = -1;
        int addr = 0;
        app::workflow::WorkflowController& workflow;
        app::ui::controllers::OperationQueueController& operationQueue;
        app::ui::presenters::OperationQueuePresenter& operationQueuePresenter;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(int, int)> runSettingsFlow;
        std::function<void()> refreshActionButtons;
    };

    struct RangeContext
    {
        bool portOpen = false;
        bool pollingTabActive = false;
        app::workflow::WorkflowController& workflow;
        app::ui::controllers::OperationQueueController& operationQueue;
        app::ui::presenters::OperationQueuePresenter& operationQueuePresenter;
        app::ui::controllers::DevicePollingController& pollingController;
        std::function<void()> runPollingFlow;
        std::function<void()> runNonPollingFlow;
        std::function<void()> refreshActionButtons;
    };

    void TickSettings(SettingsContext& context) const;
    void TickRange(RangeContext& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_POLLINGENGINECONTROLLER_H
