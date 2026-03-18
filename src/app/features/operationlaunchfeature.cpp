#include "app/features/operationlaunchfeature.h"

#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/ui/windows/loadingwindow.h"
#include "app/ui/windows/progresswindow.h"

namespace app::features
{
int OperationLaunchFeature::AllocateOperationId()
{
    return nextUiOperationId_++;
}

void OperationLaunchFeature::Enqueue(app::presentation::controllers::OperationQueueController& queue,
                                     app::workflow::Mode mode,
                                     std::optional<uint32_t> deviceAddr,
                                     int uiOperationId) const
{
    queue.Enqueue({mode, deviceAddr, uiOperationId});
}

int OperationLaunchFeature::EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                                           app::workflow::Mode mode,
                                           std::optional<uint32_t> deviceAddr,
                                           QWidget* parent)
{
    const int uiOperationId = AllocateOperationId();
    Enqueue(queue, mode, deviceAddr, uiOperationId);
    ShowLoading(uiOperationId, parent);
    return uiOperationId;
}

int OperationLaunchFeature::EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                                            app::workflow::Mode mode,
                                            std::optional<uint32_t> deviceAddr,
                                            const QString& title,
                                            int total,
                                            QWidget* parent)
{
    const int uiOperationId = AllocateOperationId();
    Enqueue(queue, mode, deviceAddr, uiOperationId);
    ShowProgress(title, total, uiOperationId, parent);
    return uiOperationId;
}

void OperationLaunchFeature::ShowLoading(int uiOperationId, QWidget* parent) const
{
    auto* loading = new app::ui::LoadingWindow(uiOperationId, parent);
    loading->show();
}

void OperationLaunchFeature::ShowProgress(const QString& title,
                                          int total,
                                          int uiOperationId,
                                          QWidget* parent) const
{
    auto* progress = new app::ui::progresswindow(title, total, uiOperationId, parent);
    progress->show();
}
} // namespace app::features
