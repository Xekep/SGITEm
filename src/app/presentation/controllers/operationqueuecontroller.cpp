#include "app/presentation/controllers/operationqueuecontroller.h"

#include <utility>

namespace app::presentation::controllers
{
bool OperationQueueController::Enqueue(OperationRequest request)
{
    if (!app::workflow::acceptsOperationTarget(request.mode, request.target))
        return false;
    if (request.mode == app::workflow::Mode::WriteCalibAll)
    {
        if (!request.calibrationBatch || request.calibrationBatch->addresses.isEmpty())
            return false;
    }
    else if (request.calibrationBatch)
        return false;

    queue.push_back(std::move(request));
    return true;
}

std::optional<app::workflow::Mode> OperationQueueController::NextMode() const
{
    if (queue.empty())
        return std::nullopt;
    return queue.front().mode;
}

bool OperationQueueController::TryDequeue(OperationRequest& request)
{
    if (queue.empty())
        return false;

    request = std::move(queue.front());
    queue.pop_front();
    return true;
}

bool OperationQueueController::Empty() const noexcept
{
    return queue.empty();
}

void OperationQueueController::Remove(int uiOperationId)
{
    std::erase_if(queue, [uiOperationId](const auto& request) { return request.uiOperationId == uiOperationId; });
}

void OperationQueueController::Clear()
{
    queue.clear();
}

QVector<int> OperationQueueController::RemoveCalibrationBatches()
{
    QVector<int> ids;
    std::erase_if(queue, [&ids](const auto& request) {
        if (request.mode != app::workflow::Mode::WriteCalibAll)
            return false;
        ids.append(request.uiOperationId);
        return true;
    });
    return ids;
}

QVector<int> OperationQueueController::TakePendingOperationIds()
{
    QVector<int> ids;
    for (const auto& request : queue)
    {
        if (request.uiOperationId > 0)
            ids.append(request.uiOperationId);
    }
    queue.clear();
    return ids;
}
} // namespace app::presentation::controllers



