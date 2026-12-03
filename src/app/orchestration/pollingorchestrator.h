#ifndef APP_ORCHESTRATION_POLLINGORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGORCHESTRATOR_H

#include <functional>
#include <optional>

#include <QString>
#include <QVector>

#include "app/features/polldriverfeature.h"
#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/orchestration/pollingconstants.h"
#include "app/orchestration/pollingresponseorchestrator.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/polling/pollenginecontroller.h"
#include "app/presentation/presenters/polling/pollpresenter.h"
#include "app/presentation/presenters/polling/pollviewpresenter.h"

class QWidget;
class QTimer;

namespace app::orchestration
{
class CalibrationOrchestrator;
class DeviceSessionManager;
class OperationOrchestrator;
class PollingTableOrchestrator;
}

namespace app::core
{
class Settings;
}

namespace app::presentation::controllers
{
class OperationQueueController;
class StatusBarCoordinator;
}

namespace app::presentation::presenters
{
class OperationQueuePresenter;
}

namespace app::workflow
{
class WorkflowController;
}

namespace app::orchestration
{
/// @brief Выполняет цикл опроса и обновляет представление активного диапазона.
class PollingOrchestrator
{
public:
    static constexpr int kWorkDeviceCount = polling::kWorkDeviceCount;
    static constexpr int kCalibrationDeviceCount = polling::kCalibrationDeviceCount;
    static constexpr int kDedicatedDeviceSessionIndex = polling::kDedicatedDeviceSessionIndex;
    static constexpr int kDeviceSessionCount = kDedicatedDeviceSessionIndex + 1;
    static constexpr int kPollDriverTickMs = polling::kPollDriverTickMs;
    static constexpr int kResetCalibrationDrainTicks = 80;
    static constexpr int kResetDeviceTimeoutTicks = 200;
    static constexpr int kBroadcastResetPollHoldMs = 1000;
    static constexpr qint64 kSignalTooltipRefreshIntervalMs = 350;

    struct TickInputs
    {
        int tabIndex = 0;
        int settingsAddress = 0;
        bool legacyFallbackEnabled = true;
        bool hasTempCompAccess = false;
        bool tempCompTableValid = true;
        uint orgId = 0;
        int temperatureCorrection = 0;
    };

    struct RuntimeBindings
    {
        QTimer& timer;
        app::features::PollDriverFeature& driver;
        app::workflow::WorkflowController& workflow;
        DeviceSessionManager& sessions;
        app::presentation::controllers::OperationQueueController& queue;
        app::presentation::controllers::StatusBarCoordinator& statusBar;
        OperationOrchestrator& operations;
        std::function<void()> tryAutoReconnectPort;
    };

    struct TableBindings
    {
        QWidget& parent;
        PollingTableOrchestrator& view;
        std::function<void()> refreshActionButtons;
        std::function<void()> refreshCalibrationSelection;
    };

    struct SettingsExchange
    {
        std::function<bool()> readInProgress;
        std::function<bool()> writeStarted;
        std::function<void(int targetAddress)> tick;
        std::function<void()> cancelWrite;
    };

    struct RangeWriteBindings
    {
        CalibrationOrchestrator& calibration;
        const app::core::Settings& settings;
    };

    explicit PollingOrchestrator(app::features::PollingTabsFeature& deviceViews)
        : pollingResponseOrchestrator_(pollViewPresenter_,
                                       deviceViews,
                                       pollingVisualsFeature_,
                                       pollingSignalFeature_,
                                       pollingStatusFeature_)
    {
    }

    void Initialize(int activeDeviceCount)
    {
        pollingVisualsFeature_.Initialize(activeDeviceCount);
        pollingSignalFeature_.ResetScheduling();
        pollCadenceController_.Reset();
    }

    app::presentation::polling::PollCadenceController& Cadence() { return pollCadenceController_; }
    app::features::PollingSignalFeature& Signals() { return pollingSignalFeature_; }
    app::features::PollingStatusFeature& Status() { return pollingStatusFeature_; }
    app::features::PollingVisualsFeature& Visuals() { return pollingVisualsFeature_; }

    void BindTick(RuntimeBindings runtime, TableBindings tables,
                  SettingsExchange settingsExchange, RangeWriteBindings rangeWrite);
    void TickUi(const TickInputs& inputs);
    void StartDiscovery(std::function<void(const QVector<int>&)> applyAddresses);

    void CancelPollForRow(int row);
    void ResetForPortStarted();
    void ResetForPortStopped();
    void ResetCadence();

private:
    struct TickBindings
    {
        RuntimeBindings runtime;
        TableBindings tables;
        SettingsExchange settingsExchange;
        RangeWriteBindings rangeWrite;
    };

    struct ActiveRange
    {
        int baseAddress;
        int deviceCount;
    };

    void TickSettings(const TickBindings& bindings, const TickInputs& inputs);
    void TickActiveRange(const TickBindings& bindings, const TickInputs& inputs,
                         ActiveRange range, bool portOpen);
    void PollActiveRange(const RuntimeBindings& runtime, const TableBindings& tables,
                         const TickInputs& inputs, ActiveRange range, bool portOpen);
    void TickRangeWrite(const TickBindings& bindings, const TickInputs& inputs, ActiveRange range);

    std::optional<TickBindings> tickBindings_;
    app::presentation::presenters::OperationQueuePresenter operationQueuePresenter_;
    app::presentation::polling::PollCadenceController pollCadenceController_;
    app::presentation::polling::PollEngineController pollEngineController_;
    app::features::PollingSignalFeature pollingSignalFeature_;
    app::features::PollingStatusFeature pollingStatusFeature_;
    app::features::PollingVisualsFeature pollingVisualsFeature_;
    app::presentation::polling::PollPresenter pollPresenter_;
    app::presentation::polling::PollViewPresenter pollViewPresenter_;
    PollingResponseOrchestrator pollingResponseOrchestrator_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGORCHESTRATOR_H


