#ifndef APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H
#define APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H

#include <functional>

#include <QColor>

#include "app/features/primarysettings/primarysettingsfeature.h"
#include "app/features/primarysettings/primarysettingsreadflowfeature.h"
#include "app/presentation/controllers/primarysettingscoordinator.h"
#include "app/presentation/presenters/settings/settingspresenter.h"
#include "app/ui/windows/primarysettingstab.h"
#include "domain/sgitem.h"

namespace app::core
{
class Activate;
class Settings;
}

class QObject;
class QWidget;

namespace app::features
{
class PollingStatusFeature;
}

namespace app::presentation::controllers
{
class StatusBarCoordinator;
}

namespace app::workflow
{
class WorkflowController;
}

namespace app::orchestration
{
class PrimarySettingsOrchestrator
{
public:
    struct ValidationState
    {
        bool settingsTableOk = false;
        bool tempCompTableOk = true;
    };

    struct StartReadArgs
    {
        QObject* owner = nullptr;
        int settingsTabIndex = 0;
        int sessionIndex = 0;
        int sessionCount = 0;
        int targetAddress = 0;
        int maxAttempts = 0;
        int retryDelayMs = 0;
        app::core::Activate* activate = nullptr;
        app::ui::tabs::PrimarySettingsTab* tab = nullptr;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<int()> currentTabIndex;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<device::IDeviceSession*(int)> sessionAt;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void()> refreshWriteAvailability;
        std::function<void(bool)> emitVerifyData;
    };

    struct StartWriteArgs
    {
        app::core::Activate* activate = nullptr;
        app::ui::tabs::PrimarySettingsTab* tab = nullptr;
        bool resetRequested = false;
        int lifeCounterValue = 0;
        bool* settingsTableValid = nullptr;
        bool* tempCompTableValid = nullptr;
        domain::PrimarySettings* pendingPrimarySettings = nullptr;
        domain::TempComp* pendingTempCompSettings = nullptr;
        bool* shouldWriteTempCompAfterPrimary = nullptr;
        std::function<void(bool)> emitVerifyData;
        std::function<void()> enqueueWriteSettings;
    };

    struct TickPresenterArgs
    {
        device::IDeviceSession* session = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        domain::PrimarySettings* pendingPrimarySettings = nullptr;
        domain::TempComp* pendingTempCompSettings = nullptr;
        bool* shouldWriteTempCompAfterPrimary = nullptr;
        int targetSessionIndex = -1;
        int targetAddress = 0;
        std::function<void(bool)> emitVerifyData;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
    };

    app::features::primarysettings::PrimarySettingsFeature& Feature() { return feature_; }
    app::features::primarysettings::PrimarySettingsReadFlowFeature& ReadFlow() { return readFlow_; }
    app::presentation::settings::PrimarySettingsCoordinator& Coordinator() { return coordinator_; }
    app::presentation::settings::SettingsPresenter& Presenter() { return settingsPresenter_; }

    void InitializeTabLayout(app::ui::tabs::PrimarySettingsTab* tab,
                             QObject* eventFilterTarget,
                             const app::ui::tabs::PrimarySettingsTab::Callbacks& callbacks) const;
    void SyncUnifiedFromLegacy(app::core::Activate& activate,
                               app::ui::tabs::PrimarySettingsTab* tab) const;
    void SyncLegacyFromUnified(app::ui::tabs::PrimarySettingsTab* tab, int row) const;
    void SyncLegacyForVerification(app::ui::tabs::PrimarySettingsTab* tab) const;
    void UpdateReadOverlayGeometry(app::ui::tabs::PrimarySettingsTab* tab) const;
    void UpdateReadOverlayText(app::ui::tabs::PrimarySettingsTab* tab) const;
    void SetReadInProgress(app::ui::tabs::PrimarySettingsTab* tab, bool active) const;
    ValidationState ValidateSettingsTab(app::core::Activate& activate,
                                        app::ui::tabs::PrimarySettingsTab* tab) const;
    bool ValidateTempCompTab(app::ui::tabs::PrimarySettingsTab* tab) const;
    void FinalizeRead(app::core::Activate& activate,
                      app::ui::tabs::PrimarySettingsTab* tab,
                      const std::function<void()>& refreshWriteAvailability) const;
    void ApplySensorTypeDefaults(app::core::Activate& activate,
                                 const app::core::Settings& settings,
                                 app::ui::tabs::PrimarySettingsTab* tab,
                                 bool* tempCompTableValid,
                                 const std::function<void()>& refreshSettingsState) const;
    void StartRead(const StartReadArgs& args);
    void CancelRead(app::ui::tabs::PrimarySettingsTab* tab,
                    const std::function<void()>& releaseExclusiveWriteWindow);
    bool StartWrite(const StartWriteArgs& args);
    void TickPresenter(const TickPresenterArgs& args);

    app::presentation::settings::SettingsReadPresenter::Context MakeReadContext(
        const app::ui::tabs::PrimarySettingsTab* tab,
        bool disableTempComp) const;

    app::presentation::settings::SettingsWritePresenter::Context MakeWriteContext(
        app::core::Activate& activate,
        const app::ui::tabs::PrimarySettingsTab* tab,
        bool tempCompTableOk,
        bool resetRequested,
        int lifeCounterValue,
        const std::function<QString(int)>& textAtRow) const;

    app::presentation::settings::SettingsValidationPresenter::Context MakeValidationContext(
        app::core::Activate& activate,
        const app::ui::tabs::PrimarySettingsTab* tab,
        const QColor& normalColor,
        const QColor& errorColor,
        const std::function<QString(int)>& textAtRow,
        const std::function<void(int, const QColor&)>& setRowColor) const;

private:
    app::features::primarysettings::PrimarySettingsFeature feature_;
    app::features::primarysettings::PrimarySettingsReadFlowFeature readFlow_;
    app::presentation::settings::PrimarySettingsCoordinator coordinator_;
    app::presentation::settings::SettingsPresenter settingsPresenter_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H
