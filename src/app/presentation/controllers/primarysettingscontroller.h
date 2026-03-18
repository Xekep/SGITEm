#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H

#include <optional>

#include "app/presentation/presenters/settings/settingsreadpresenter.h"
#include "app/presentation/presenters/settings/settingswritepresenter.h"
#include "device/devicesession.h"

namespace app::presentation::settings
{
class PrimarySettingsController
{
public:
    struct ReadContext
    {
        device::DeviceSnapshot snapshot;
        app::presentation::settings::SettingsReadPresenter::Context presenterContext;
    };

    struct SettingsWriteContext
    {
        bool settingsTableOk = false;
        app::presentation::settings::SettingsWritePresenter::Context presenterContext;
    };

    std::optional<app::presentation::settings::SettingsReadPresenter::Result>
    BuildReadResult(const ReadContext& context) const;

    std::optional<app::presentation::settings::SettingsWritePresenter::Result>
    BuildSettingsWriteResult(const SettingsWriteContext& context) const;
};
} // namespace app::presentation::settings

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H



