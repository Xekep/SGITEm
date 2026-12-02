#include "app/features/portlifecyclefeature.h"

#include <utility>

#include "app/core/settings.h"
#include "app/features/polldriverfeature.h"
#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/operationorchestrator.h"
#include "app/orchestration/pollingorchestrator.h"
#include "workflow/workflowcontroller.h"

namespace app::features
{
namespace
{
constexpr int kAutoReconnectIntervalTicks = 67;
}

void PortLifecycleFeature::Bind(Runtime runtime, Hooks hooks)
{
    bindings_.emplace(Bindings{runtime, std::move(hooks)});
}

void PortLifecycleFeature::HandleStartStop(bool startRequested)
{
    if (!bindings_)
        return;

    const auto& [runtime, hooks] = *bindings_;
    startRequested_ = startRequested;
    hooks.cancelOperations(true);
    autoReconnectTicksLeft_ = 0;

    const auto& config = runtime.settings.App();
    if (startRequested_)
    {
        if (!runtime.sessions.OpenPort(config.portName))
        {
            startRequested_ = false;
            runtime.polling.ResetForPortStopped();
            hooks.onEvent(PortEvent::OpenFailed, config.portName);
            return;
        }

        runtime.driver.ResetBroadcastResetState();
        hooks.applySignalStatsSettings();
        runtime.sessions.OpenAllProtocols(false, config.legacyProtocolEnabled);
        runtime.workflow.resumePolling();
        runtime.polling.ResetCadence();
        runtime.polling.ResetForPortStarted();
        hooks.onEvent(PortEvent::Started, config.portName);
        return;
    }

    runtime.driver.ResetBroadcastResetState();
    runtime.sessions.CloseAllProtocols();
    runtime.polling.ResetForPortStopped();
    runtime.operations.ReleaseExclusiveWriteWindow(runtime.workflow);
    hooks.onEvent(PortEvent::Stopped, config.portName);
    runtime.sessions.ClosePort();
}

void PortLifecycleFeature::TryAutoReconnect()
{
    if (!bindings_ || !startRequested_)
        return;

    const auto& [runtime, hooks] = *bindings_;
    if (runtime.sessions.IsPortOpen())
    {
        autoReconnectTicksLeft_ = 0;
        return;
    }

    hooks.cancelOperations(false);
    if (autoReconnectTicksLeft_ > 0)
    {
        --autoReconnectTicksLeft_;
        return;
    }
    autoReconnectTicksLeft_ = kAutoReconnectIntervalTicks;

    const auto& config = runtime.settings.App();
    if (!runtime.sessions.OpenPort(config.portName))
    {
        hooks.onEvent(PortEvent::ReconnectWaiting, config.portName);
        return;
    }

    runtime.sessions.OpenAllProtocols(false, config.legacyProtocolEnabled);
    runtime.sessions.DisconnectAll();
    runtime.workflow.resumePolling();
    runtime.polling.ResetCadence();
    hooks.onEvent(PortEvent::Recovered, config.portName);
}
} // namespace app::features
