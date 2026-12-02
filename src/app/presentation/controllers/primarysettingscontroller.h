#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H

#include <functional>
#include <optional>

#include "app/presentation/presenters/settings/settingsreadpresenter.h"
#include "app/presentation/presenters/settings/settingsvalidationpresenter.h"
#include "app/presentation/presenters/settings/settingswritepresenter.h"

namespace app::core
{
class Activate;
class Settings;
}

namespace app::ui::tabs
{
class PrimarySettingsTab;
}

namespace device
{
struct DeviceSnapshot;
}

namespace app::presentation::settings
{
/// Maps the primary settings form to validated input and presents values read from a device.
class PrimarySettingsController
{
public:
    struct ValidationState
    {
        bool settingsTableOk = false;
        bool tempCompTableOk = true;
    };

    struct PreparedWrite
    {
        ValidationState validation;
        std::optional<SettingsWritePresenter::Result> values;
    };

    PrimarySettingsController(app::core::Activate& activate, app::ui::tabs::PrimarySettingsTab& tab);

    void SyncUnifiedFromLegacy() const;
    ValidationState ValidateSettingsTab() const;
    bool ValidateTempCompTab() const;
    bool ApplySensorTypeDefaults(const app::core::Settings& settings) const;

    bool IsCurrent() const;
    bool ReadInProgress() const;
    void SetReadInProgress(bool active);
    void ShowReadStarted(bool broadcast);
    void ShowReadFailure();
    void ShowWriteRejection();

    std::optional<SettingsReadPresenter::Result> BuildReadResult(const device::DeviceSnapshot& snapshot) const;
    void ApplyReadResult(const SettingsReadPresenter::Result& result);
    PreparedWrite PrepareWrite(bool resetRequested, int sensorResourceValue) const;

private:
    SettingsReadPresenter::Context MakeReadContext(bool disableTempComp) const;
    SettingsWritePresenter::Context MakeWriteContext(bool tempCompTableOk,
                                                     bool resetRequested,
                                                     int sensorResourceValue) const;
    SettingsValidationPresenter::Context MakeValidationContext(
        const std::function<QString(int)>& textAtRow,
        const std::function<void(int, const QColor&)>& setRowColor) const;

    app::core::Activate& activate_;
    app::ui::tabs::PrimarySettingsTab& tab_;
};
} // namespace app::presentation::settings

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H



