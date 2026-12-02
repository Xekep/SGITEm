#ifndef APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H
#define APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H

#include <functional>

#include "app/features/primarysettings/primarysettingsreadflowfeature.h"
#include "app/features/primarysettings/primarysettingswriteflow.h"
#include "app/presentation/controllers/primarysettingscontroller.h"

namespace app::features
{
class PollingStatusFeature;
}

namespace app::presentation::controllers
{
class OperationQueueController;
class StatusBarCoordinator;
}

namespace app::workflow
{
class WorkflowController;
}

namespace app::orchestration
{
/// @brief Управляет чтением и записью первичных настроек в выделенной сессии.
class PrimarySettingsOrchestrator
{
public:
    using WriteCompletion = app::features::primarysettings::PrimarySettingsWriteFlow::Completion;
    using WriteCompleted = std::function<void(const WriteCompletion&)>;

    using ValidationState = app::presentation::settings::PrimarySettingsController::ValidationState;

    struct BusAccess
    {
        std::function<bool()> tryAcquire;
        std::function<void()> release;
    };

    struct WriteRequest
    {
        int targetAddress = -1;
        int operationId = 0;
        bool resetRequested = false;
        int sensorResourceValue = 0;
    };

    PrimarySettingsOrchestrator(app::presentation::settings::PrimarySettingsController& form,
                                app::workflow::WorkflowController& workflow,
                                app::presentation::controllers::OperationQueueController& queue);
    void BindExchange(device::IDeviceSession& session,
                      app::features::PollingStatusFeature& pollingStatus,
                      app::presentation::controllers::StatusBarCoordinator& statusBar,
                      BusAccess bus);
    void SetCompletionHandlers(WriteCompleted writeCompleted,
                               std::function<void()> refreshWriteAvailability);

    /// @brief Запускает асинхронное чтение первичных настроек.
    void StartRead(int targetAddress);
    void CancelRead();
    bool ReadInProgress() const;

    /// @brief Валидирует и подготавливает запись первичных настроек.
    ValidationState StartWrite(const WriteRequest& request);

    void TickExchange(int targetAddress);
    bool IsWriteStarted() const { return writeFlow_.Started(); }
    void CancelWrite();

private:
    void HandleReadReady(const device::DeviceSnapshot& snapshot);
    void HandleReadFailure(int address, app::features::primarysettings::PrimarySettingsReadFlowFeature::Failure reason);
    void TickWrite(int targetAddress);
    void TickReadPoll(int targetAddress);
    void PublishWriteCompletion(const WriteCompletion& completion);

    app::presentation::settings::PrimarySettingsController& form_;
    app::workflow::WorkflowController& workflow_;
    app::presentation::controllers::OperationQueueController& queue_;
    device::IDeviceSession* session_ = nullptr;
    app::features::PollingStatusFeature* pollingStatus_ = nullptr;
    app::presentation::controllers::StatusBarCoordinator* statusBar_ = nullptr;
    std::function<void()> releaseBus_;
    WriteCompleted writeCompleted_;
    std::function<void()> refreshWriteAvailability_;
    app::features::primarysettings::PrimarySettingsReadFlowFeature readFlow_;
    app::features::primarysettings::PrimarySettingsWriteFlow writeFlow_;
    int readPollWaitTicks_ = 0;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H
