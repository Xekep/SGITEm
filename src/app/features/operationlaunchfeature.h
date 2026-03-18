#ifndef APP_FEATURES_OPERATIONLAUNCHFEATURE_H
#define APP_FEATURES_OPERATIONLAUNCHFEATURE_H

#include <optional>

#include <QString>
#include <QWidget>

#include "workflow/workflowtypes.h"

namespace app::presentation::controllers
{
class OperationQueueController;
}

namespace app::features
{
class OperationLaunchFeature
{
public:
    int AllocateOperationId();

    void Enqueue(app::presentation::controllers::OperationQueueController& queue,
                 app::workflow::Mode mode,
                 std::optional<uint32_t> deviceAddr,
                 int uiOperationId) const;

    int EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                       app::workflow::Mode mode,
                       std::optional<uint32_t> deviceAddr,
                       QWidget* parent);

    int EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                        app::workflow::Mode mode,
                        std::optional<uint32_t> deviceAddr,
                        const QString& title,
                        int total,
                        QWidget* parent);

    void ShowLoading(int uiOperationId, QWidget* parent) const;
    void ShowProgress(const QString& title, int total, int uiOperationId, QWidget* parent) const;

private:
    int nextUiOperationId_ = 1;
};
} // namespace app::features

#endif // APP_FEATURES_OPERATIONLAUNCHFEATURE_H
