#ifndef APP_FEATURES_PORTLIFECYCLEFEATURE_H
#define APP_FEATURES_PORTLIFECYCLEFEATURE_H

#include <functional>
#include <optional>

#include <QString>

namespace app::core { class Settings; }
namespace app::orchestration
{
class DeviceSessionManager;
class OperationOrchestrator;
class PollingOrchestrator;
}
namespace app::workflow { class WorkflowController; }

namespace app::features
{
class PollDriverFeature;

enum class PortEvent { Started, Stopped, OpenFailed, ReconnectWaiting, Recovered };

class PortLifecycleFeature
{
public:
    struct Runtime
    {
        app::orchestration::DeviceSessionManager& sessions;
        app::orchestration::PollingOrchestrator& polling;
        app::workflow::WorkflowController& workflow;
        PollDriverFeature& driver;
        app::orchestration::OperationOrchestrator& operations;
        const app::core::Settings& settings;
    };

    struct Hooks
    {
        std::function<void(bool clearPending)> cancelOperations;
        std::function<void()> applySignalStatsSettings;
        std::function<void(PortEvent, const QString&)> onEvent;
    };

    void Bind(Runtime runtime, Hooks hooks);
    void HandleStartStop(bool startRequested);
    void TryAutoReconnect();

private:
    struct Bindings
    {
        Runtime runtime;
        Hooks hooks;
    };

    std::optional<Bindings> bindings_;
    bool startRequested_ = false;
    int autoReconnectTicksLeft_ = 0;
};
} // namespace app::features

#endif // APP_FEATURES_PORTLIFECYCLEFEATURE_H
