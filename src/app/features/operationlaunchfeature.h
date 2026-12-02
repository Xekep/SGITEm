#ifndef APP_FEATURES_OPERATIONLAUNCHFEATURE_H
#define APP_FEATURES_OPERATIONLAUNCHFEATURE_H

#include <QString>
#include <QWidget>

#include "workflow/workflowtypes.h"
#include "app/presentation/models/operationfeedback.h"

namespace app::presentation::controllers
{
class OperationQueueController;
}

namespace app::features
{
class OperationLaunchFeature
{
public:
    explicit OperationLaunchFeature(const app::presentation::models::OperationFeedback& feedback)
        : feedback_(feedback)
    {
    }

    int AllocateOperationId();

    int EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                       app::workflow::Mode mode,
                       app::workflow::OperationTarget target,
                       QWidget* parent);

    int EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                        app::workflow::Mode mode,
                        app::workflow::OperationTarget target,
                        const QString& title,
                        int total,
                        QWidget* parent);

    void ShowLoading(int uiOperationId, QWidget* parent) const;
    void ShowProgress(const QString& title, int total, int uiOperationId, QWidget* parent) const;

private:
    const app::presentation::models::OperationFeedback& feedback_;
    int nextUiOperationId_ = 1;
};
} // namespace app::features

#endif // APP_FEATURES_OPERATIONLAUNCHFEATURE_H
