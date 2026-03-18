#ifndef APP_UI_PRESENTERS_OPERATIONQUEUEPRESENTER_H
#define APP_UI_PRESENTERS_OPERATIONQUEUEPRESENTER_H

#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"

namespace app::presentation::presenters
{
class OperationQueuePresenter
{
public:
    struct Context
    {
        app::workflow::WorkflowController& workflow;
        app::presentation::controllers::OperationQueueController& queue;
        bool settingsOnly = false;
    };

    bool TryStart(Context& context) const;
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_OPERATIONQUEUEPRESENTER_H




