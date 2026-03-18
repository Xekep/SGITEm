#include "app/presentation/controllers/operationqueuecontroller.h"

namespace app::presentation::controllers
{
void OperationQueueController::Enqueue(const OperationRequest& request)
{
    queue.push_back(request);
}

bool OperationQueueController::PeekFront(OperationRequest& request) const
{
    if (queue.empty())
        return false;

    request = queue.front();
    return true;
}

bool OperationQueueController::TryDequeue(OperationRequest& request)
{
    if (queue.empty())
        return false;

    request = queue.front();
    queue.pop_front();
    return true;
}

bool OperationQueueController::Empty() const noexcept
{
    return queue.empty();
}

void OperationQueueController::Clear()
{
    queue.clear();
}
} // namespace app::presentation::controllers



