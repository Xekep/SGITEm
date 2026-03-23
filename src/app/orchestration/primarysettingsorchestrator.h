#ifndef APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H
#define APP_ORCHESTRATION_PRIMARYSETTINGSORCHESTRATOR_H

#include <functional>

#include <QColor>

#include "app/features/primarysettings/primarysettingsfeature.h"
#include "app/features/primarysettings/primarysettingsreadflowfeature.h"
#include "app/presentation/controllers/primarysettingscoordinator.h"
#include "app/presentation/presenters/settings/settingspresenter.h"

namespace app::core
{
class Activate;
}

namespace app::ui::tabs
{
class PrimarySettingsTab;
}

namespace app::orchestration
{
class PrimarySettingsOrchestrator
{
public:
    app::features::primarysettings::PrimarySettingsFeature& Feature() { return feature_; }
    app::features::primarysettings::PrimarySettingsReadFlowFeature& ReadFlow() { return readFlow_; }
    app::presentation::settings::PrimarySettingsCoordinator& Coordinator() { return coordinator_; }
    app::presentation::settings::SettingsPresenter& Presenter() { return settingsPresenter_; }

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
