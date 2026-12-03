#ifndef APP_ORCHESTRATION_POLLINGNAVIGATION_H
#define APP_ORCHESTRATION_POLLINGNAVIGATION_H

#include <functional>
#include <optional>

#include "app/orchestration/pollingtableorchestrator.h"
#include "app/presentation/controllers/tabflowcoordinator.h"
#include "app/ui/windows/addresscontrolpanel.h"

class QTimer;

namespace app::features
{
class PollDriverFeature;
class PollingSignalFeature;
}

namespace app::presentation::controllers
{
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

namespace app::orchestration
{
class DeviceSessionManager;

class PollingNavigation
{
public:
    struct Runtime
    {
        QTimer& timer;
        app::features::PollDriverFeature& driver;
        app::workflow::WorkflowController& workflow;
        DeviceSessionManager& sessions;
        app::presentation::polling::PollCadenceController& cadence;
        app::presentation::controllers::StatusBarCoordinator& statusBar;
    };

    struct Hooks
    {
        std::function<void()> refreshActionButtons;
        std::function<void()> refreshCalibrationSelection;
        std::function<void()> refreshStopwatch;
        std::function<void()> refreshAddressControlPanel;
        std::function<void()> syncSystemInfoPermissions;
        std::function<void()> revisitCurrentTab;
        std::function<void(int row)> cancelPollForRow;
        std::function<void()> restartPolling;
    };

    PollingNavigation(app::features::PollingVisualsFeature& visuals,
                      app::features::PollingSignalFeature& signalFeature);

    void Bind(Runtime runtime, QTableWidget& workTable, QTableWidget& calibrationTable, Hooks hooks,
              int initialTabIndex);
    PollingTableOrchestrator& Tables() { return tables_; }
    const PollingTableOrchestrator& Tables() const { return tables_; }

    void HandleTabChanged(int tabIndex);
    void ChangePollCount(int requestedCount);
    void ShiftBaseAddress(int step);
    void ApplyDiscoveredAddresses(const QVector<int>& addresses);
    app::ui::AddressControlPanel::State AddressPanelState(int tabIndex, int settingsAddress) const;
    std::optional<int> RowForAddress(int address) const;

    void RefreshRangeTables();
    void RefreshSignalCells(bool preserveExcluded = false);
    void RefreshAfterBroadcastReset();
    void RefreshAfterAddressedReset(uint address);
    void ToggleHideExcludedRows();
    bool HandleHeaderDragEvent(QObject* watched, QEvent* event, int tabIndex);
    bool HandleBulkExcludeEvent(QObject* watched, QEvent* event, int tabIndex);

private:
    struct Bindings
    {
        Runtime runtime;
        Hooks hooks;
    };

    void OnRowExclusionChanged(int row, bool excluded);
    QTableWidget* TableForTab(int index) const;

    app::features::PollingVisualsFeature& visuals_;
    app::features::PollingSignalFeature& signals_;
    PollingTableOrchestrator tables_;
    app::presentation::controllers::TabFlowCoordinator tabFlow_;
    std::optional<Bindings> bindings_;
    int lastTabIndex_ = 0;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGNAVIGATION_H
