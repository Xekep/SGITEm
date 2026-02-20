#ifndef APP_UI_CONTROLLERS_COMMANDPIPELINECONTROLLER_H
#define APP_UI_CONTROLLERS_COMMANDPIPELINECONTROLLER_H

#include <optional>

#include "app/presentation/controllers/operationqueuecontroller.h"

namespace app::ui::controllers
{
class CommandPipelineController
{
public:
    void Enqueue(OperationQueueController& queue,
                 app::workflow::Mode mode,
                 std::optional<uint32_t> deviceAddr = std::nullopt) const;
    void EnqueueAddressed(OperationQueueController& queue,
                          app::workflow::Mode mode,
                          uint32_t deviceAddr) const;
    void Clear(OperationQueueController& queue) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_COMMANDPIPELINECONTROLLER_H
