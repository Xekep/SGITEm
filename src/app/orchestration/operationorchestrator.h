#ifndef APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H
#define APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H

#include <functional>
#include <optional>

#include <QString>
#include <QVector>
#include <QWidget>

#include "app/features/operationlaunchfeature.h"
#include "app/features/rangewritefeature.h"
#include "app/presentation/presenters/resetpresenter.h"
#include "app/presentation/presenters/writeoperationspresenter.h"

class QTimer;

namespace app::core
{
class Settings;
}

namespace app::orchestration
{
class CalibrationOrchestrator;
class DeviceSessionManager;
}

namespace app::features
{
class PollDriverFeature;
}

namespace app::presentation::controllers
{
class OperationQueueController;
class StatusBarCoordinator;
}

namespace app::presentation::polling
{
class PollCadenceController;
}

namespace app::orchestration
{
/// @brief Управляет запуском batch-операций записи, сбросов и связанных окон прогресса.
///
/// Класс изолирует сценарии записи/сброса от `MainWindow` и держит состояние,
/// которое нужно только во время операций над группой приборов.
class OperationOrchestrator
{
public:
    /// @brief Аргументы одного тика batch-записи по диапазону адресов.
    struct RangeWriteArgs
    {
        int baseAddr = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        const QVector<int>* excluded = nullptr;
        app::orchestration::DeviceSessionManager* deviceSessionManager = nullptr;
        app::orchestration::CalibrationOrchestrator* calibrationOrchestrator = nullptr;
        uint orgId = 0;
        const app::core::Settings* settings = nullptr;
        int activePollDeviceCount = 0;
        int tempValue = 0;
        int defaultLife = 0;
        int resetCalibrationDrainTicks = 0;
        int addressedResetTimeoutTicks = 0;
        std::function<void()> refreshActionButtonsState;
        std::function<void(int)> markPollingRowStale;
        std::function<void()> preservePollingRowVisuals;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void()> delayPollingResume;
    };

    /// @brief Аргументы addressed reset для одного прибора.
    struct ResetDeviceArgs
    {
        int baseAddr = 0;
        int timeoutTicks = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        app::orchestration::DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void()> delayPollingResume;
    };

    struct ResetBindings
    {
        app::workflow::WorkflowController& workflow;
        app::presentation::controllers::OperationQueueController& queue;
        app::presentation::polling::PollCadenceController& cadence;
        app::orchestration::DeviceSessionManager& sessions;
        app::features::PollDriverFeature& driver;
        app::presentation::controllers::StatusBarCoordinator& status;
        QTimer& timer;
        QWidget& dialogParent;
        int pollDriverTickMs;
        int pollHoldMs;
        std::function<void()> cancelSettingsWrite;
        std::function<void(app::workflow::DeviceAddress)> prepareAddressedReset;
        std::function<void()> prepareBroadcastReset;
    };

    /// @brief Выделяет новый UI-идентификатор операции.
    int AllocateOperationId();
    app::presentation::models::OperationFeedback& Feedback() { return feedback_; }
    void ReportCurrentResult(const app::workflow::WorkflowController& workflow, const QString& text, bool success);
    void FinishCurrentProgress(app::workflow::WorkflowController& workflow);

    /// @brief Ставит операцию в очередь и показывает окно загрузки.
    int EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                       app::workflow::Mode mode,
                       app::workflow::OperationTarget target,
                       QWidget* parent);

    /// @brief Ставит batch-операцию в очередь и показывает окно прогресса.
    int EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                        app::workflow::Mode mode,
                        app::workflow::OperationTarget target,
                        const QString& title,
                        int total,
                        QWidget* parent);

    void ShowLoading(int uiOperationId, QWidget* parent);

    /// @brief Резервирует эксклюзивное окно записи для одной сессии.
    bool EnsureExclusiveWriteWindow(app::workflow::WorkflowController& workflow,
                                    app::orchestration::DeviceSessionManager& deviceSessionManager,
                                    int targetIndex);

    /// @brief Снимает эксклюзивное окно записи и возвращает polling в обычный режим.
    void ReleaseExclusiveWriteWindow(app::workflow::WorkflowController& workflow);

    /// @brief Сбрасывает временное состояние batch-записи по диапазону.
    void QueueCalibrationBatch(app::presentation::controllers::OperationQueueController& queue,
                               app::workflow::CalibrationBatchRequest request, QWidget* parent);
    void CancelCalibrationBatches(app::workflow::WorkflowController& workflow,
                                  app::presentation::controllers::OperationQueueController& queue);
    void CancelForPortChange(app::workflow::WorkflowController& workflow,
                             app::presentation::controllers::OperationQueueController& queue,
                             bool clearPending);
    void ResumePollingAfterNavigation(app::workflow::WorkflowController& workflow);

    /// @brief Продвигает batch-операцию записи/калибровки по диапазону.
    void TickRangeWrite(const RangeWriteArgs& args);

    void BindResetCommands(ResetBindings bindings);
    void QueueResetDevice(app::workflow::DeviceAddress address);

    /// @brief Продвигает выполнение addressed reset.
    void TickResetDevice(const ResetDeviceArgs& args);

    void BeginBroadcastResetAll();

private:
    void CancelOperationsForReset(const ResetBindings& bindings);
    /// @brief Собирает низкоуровневый context для `RangeWriteFeature`.
    app::features::RangeWriteFeature::Context BuildRangeWriteContext(const RangeWriteArgs& args);
    void FinishVerification(app::workflow::WorkflowController& workflow, bool success,
                            int baseAddr, int sessionCount,
                            const std::function<void(int)>& markPollingRowStale);

    app::presentation::models::OperationFeedback feedback_;
    app::features::OperationLaunchFeature operationLaunchFeature_{feedback_};
    app::features::RangeWriteFeature rangeWriteFeature_;
    app::presentation::presenters::WriteOperationsPresenter writeOperationsPresenter_;
    app::presentation::presenters::ResetPresenter resetPresenter_;
    std::optional<ResetBindings> resetBindings_;
    bool exclusiveWriteWindowActive_ = false;
    int exclusiveWriteWindowTarget_ = -1;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H
