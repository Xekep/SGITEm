#ifndef APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H
#define APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H

#include "app/presentation/namespacealiases.h"
#include <cstdint>
#include <optional>
#include <deque>
#include "workflow/workflowtypes.h"

namespace app::presentation::controllers
{
struct OperationRequest
{
    app::workflow::Mode mode = app::workflow::Mode::SendRequestData;
    std::optional<uint32_t> deviceAddr;
    int uiOperationId = 0;
};

class OperationQueueController
{
public:
    void Enqueue(const OperationRequest& request);
    bool PeekFront(OperationRequest& request) const;
    bool TryDequeue(OperationRequest& request);
    bool Empty() const noexcept;
    void Clear();

private:
    std::deque<OperationRequest> queue;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_OPERATIONQUEUECONTROLLER_H



