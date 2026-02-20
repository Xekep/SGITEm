#include "app/presentation/controllers/commandpipelinecontroller.h"

namespace app::ui::controllers
{
void CommandPipelineController::Enqueue(OperationQueueController& queue,
                                        app::workflow::Mode mode,
                                        std::optional<uint32_t> deviceAddr) const
{
    queue.Enqueue({mode, deviceAddr});
}

void CommandPipelineController::EnqueueAddressed(OperationQueueController& queue,
                                                 app::workflow::Mode mode,
                                                 uint32_t deviceAddr) const
{
    Enqueue(queue, mode, deviceAddr);
}

void CommandPipelineController::Clear(OperationQueueController& queue) const
{
    queue.Clear();
}
} // namespace app::ui::controllers
