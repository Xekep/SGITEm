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

int OperationLaunchFeature::EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                                           app::workflow::Mode mode,
                                           app::workflow::OperationTarget target,
                                           QWidget* parent)
{
    const int uiOperationId = AllocateOperationId();
    if (!queue.Enqueue({mode, target, uiOperationId}))
        return 0;
    ShowLoading(uiOperationId, parent);
    return uiOperationId;
}

int OperationLaunchFeature::EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                                            app::workflow::Mode mode,
                                            app::workflow::OperationTarget target,
                                            const QString& title,
                                            int total,
                                            QWidget* parent)
{
    const int uiOperationId = AllocateOperationId();
    if (!queue.Enqueue({mode, target, uiOperationId}))
        return 0;
    ShowProgress(title, total, uiOperationId, parent);
    return uiOperationId;
}

void OperationLaunchFeature::ShowLoading(int uiOperationId, QWidget* parent) const
{
    auto* loading = new app::ui::LoadingWindow(feedback_, uiOperationId, parent);
    loading->show();
}

void OperationLaunchFeature::ShowProgress(const QString& title,
                                          int total,
                                          int uiOperationId,
                                          QWidget* parent) const
{
    auto* progress = new app::ui::progresswindow(feedback_, title, total, uiOperationId, parent);
    progress->show();
}
} // namespace app::features
