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
class OperationOrchestrator
{
public:
    struct RangeWriteArgs
    {
        int addr = 0;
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
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void(int)> onResetDevice;
        std::function<void()> onResetAllDevices;
    };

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

    struct QueueResetDeviceArgs
    {
        uint32_t deviceAddr = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::presentation::polling::PollCadenceController* pollCadenceController = nullptr;
        std::function<void()> prepareUiForReset;
        QWidget* parent = nullptr;
    };

    int AllocateOperationId();

    void Enqueue(app::presentation::controllers::OperationQueueController& queue,
                 app::workflow::Mode mode,
                 std::optional<uint32_t> deviceAddr,
                 int uiOperationId);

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

    void ShowLoading(int uiOperationId, QWidget* parent);

    bool EnsureExclusiveWriteWindow(app::workflow::WorkflowController& workflow,
                                    app::orchestration::DeviceSessionManager& deviceSessionManager,
                                    int targetIndex);
    void ReleaseExclusiveWriteWindow(app::workflow::WorkflowController& workflow);

    void ResetRangeWriteBatchState(app::workflow::WorkflowController& workflow);
    QVector<int>& CalibrationTargetRows();

    void TickRangeWrite(const RangeWriteArgs& args,
                        app::orchestration::CalibrationOrchestrator& calibrationOrchestrator);
    void QueueResetDevice(const QueueResetDeviceArgs& args);
    void TickResetDevice(const ResetDeviceArgs& args);
    void BeginBroadcastResetAll(const BroadcastResetArgs& args);

private:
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
