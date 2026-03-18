#ifndef APP_FEATURES_PORTLIFECYCLEFEATURE_H
#define APP_FEATURES_PORTLIFECYCLEFEATURE_H

#include <functional>
#include <memory>
#include <vector>

#include <QString>

class QAction;
class QTabWidget;
class QWidget;

namespace device
{
class DeviceBackend;
class IDeviceSession;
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

namespace app::workflow
{
class WorkflowController;
}

namespace app::features
{
class PollDriverFeature;
class PollingSignalFeature;
class PollingStatusFeature;
class PollingVisualsFeature;
class RangeWriteFeature;

class PortLifecycleFeature
{
public:
    struct Context
    {
        bool startRequested = false;
        QString portName;
        bool legacyProtocolEnabled = false;
        int settingsTabIndex = 0;
        int defaultSettingsAddress = 0;
        int defaultPollDeviceCount = 0;
        int defaultPollBaseAddress = 0;
        int autoReconnectIntervalTicks = 0;

        QAction* actionStart = nullptr;
        QAction* actionResetDevices = nullptr;
        QAction* actionSettings = nullptr;
        QAction* actionLicenseKey = nullptr;
        QTabWidget* tabWidget = nullptr;
        QWidget* workToolbarContainer = nullptr;
        QWidget* calibrationToolbarContainer = nullptr;

        device::DeviceBackend* deviceBackend = nullptr;
        std::vector<std::unique_ptr<device::IDeviceSession>>* sessions = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        app::presentation::polling::PollCadenceController* pollCadenceController = nullptr;
        app::features::PollingSignalFeature* pollingSignalFeature = nullptr;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::features::PollingVisualsFeature* pollingVisualsFeature = nullptr;
        app::features::PollDriverFeature* pollDriverFeature = nullptr;
        app::features::RangeWriteFeature* rangeWriteFeature = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;

        int* settingsAddressCurrent = nullptr;
        int* pollDeviceCountCurrent = nullptr;
        int* pollBaseAddressCurrent = nullptr;

        std::function<void()> applySignalStatsSettings;
        std::function<void()> refreshSignalCellsForCurrentRange;
        std::function<void()> refreshAddressControlPanel;
        std::function<void()> refreshActionButtonsState;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(const QString&)> showOpenPortError;
    };

    void HandleStartStop(const Context& context);
    void TryAutoReconnect(const Context& context);

private:
    void ResetBroadcastResetState(const Context& context) const;
    void ResetUiForStartedState(const Context& context) const;
    void ResetUiForStoppedState(const Context& context) const;

    int autoReconnectTicksLeft_ = 0;
};
} // namespace app::features

#endif // APP_FEATURES_PORTLIFECYCLEFEATURE_H
