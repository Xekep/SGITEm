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
class Activate;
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
        app::core::Activate* activate = nullptr;
        app::core::Settings* settings = nullptr;
        int activePollDeviceCount = 0;
        int tempValue = 0;
        int defaultLife = 0;
        int resetCalibrationDrainTicks = 0;
        std::function<void()> refreshActionButtonsState;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<bool()> isBusIdle;
        std::function<void(bool)> verifyData;
        std::function<void(int)> markPollingRowStale;
        std::function<device::WriteScope(int)> tempCorrWriteScope;
        std::function<QString(int)> protocolNameAt;
        std::function<void()> preservePollingRowVisuals;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void(int)> onResetDevice;
        std::function<void()> onResetAllDevices;
    };

    /// @brief Аргументы addressed reset для одного прибора.
    struct ResetDeviceArgs
    {
        int baseAddr = 0;
        int timeoutTicks = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        app::orchestration::DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void()> delayPollingResume;
    };

    /// @brief Аргументы широковещательного сброса всех приборов.
    struct BroadcastResetArgs
    {
        int pollDriverTickMs = 0;
        int pollHoldMs = 0;
        QTimer* pollTimer = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::presentation::polling::PollCadenceController* pollCadenceController = nullptr;
        app::orchestration::DeviceSessionManager* deviceSessionManager = nullptr;
        app::features::PollDriverFeature* pollDriverFeature = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<void()> prepareUiForReset;
    };

    /// @brief Аргументы постановки addressed reset в очередь операций.
    struct QueueResetDeviceArgs
    {
        uint32_t deviceAddr = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::presentation::polling::PollCadenceController* pollCadenceController = nullptr;
        std::function<void()> prepareUiForReset;
        QWidget* parent = nullptr;
    };

    /// @brief Выделяет новый UI-идентификатор операции.
    int AllocateOperationId();

    /// @brief Ставит операцию в очередь без показа отдельного окна.
    void Enqueue(app::presentation::controllers::OperationQueueController& queue,
                 app::workflow::Mode mode,
                 std::optional<uint32_t> deviceAddr,
                 int uiOperationId);

    /// @brief Ставит операцию в очередь и показывает окно загрузки.
    int EnqueueLoading(app::presentation::controllers::OperationQueueController& queue,
                       app::workflow::Mode mode,
                       std::optional<uint32_t> deviceAddr,
                       QWidget* parent);

    /// @brief Ставит batch-операцию в очередь и показывает окно прогресса.
    int EnqueueProgress(app::presentation::controllers::OperationQueueController& queue,
                        app::workflow::Mode mode,
                        std::optional<uint32_t> deviceAddr,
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
    void ResetRangeWriteBatchState(app::workflow::WorkflowController& workflow);

    /// @brief Возвращает набор строк, выбранных для текущей калибровки.
    QVector<int>& CalibrationTargetRows();

    /// @brief Продвигает batch-операцию записи/калибровки по диапазону.
    void TickRangeWrite(const RangeWriteArgs& args,
                        app::orchestration::CalibrationOrchestrator& calibrationOrchestrator);

    /// @brief Ставит addressed reset одного прибора в очередь.
    void QueueResetDevice(const QueueResetDeviceArgs& args);

    /// @brief Продвигает выполнение addressed reset.
    void TickResetDevice(const ResetDeviceArgs& args);

    /// @brief Запускает широковещательный сброс всех приборов.
    void BeginBroadcastResetAll(const BroadcastResetArgs& args);

private:
    /// @brief Собирает низкоуровневый context для `RangeWriteFeature`.
    app::features::RangeWriteFeature::Context BuildRangeWriteContext(const RangeWriteArgs& args) const;

    app::features::OperationLaunchFeature operationLaunchFeature_;
    app::features::RangeWriteFeature rangeWriteFeature_;
    app::presentation::presenters::WriteOperationsPresenter writeOperationsPresenter_;
    app::presentation::presenters::ResetPresenter resetPresenter_;
    bool exclusiveWriteWindowActive_ = false;
    int exclusiveWriteWindowTarget_ = -1;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_OPERATIONORCHESTRATOR_H
