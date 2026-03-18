#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H

#include "app/presentation/namespacealiases.h"
#include <optional>

#include "app/presentation/presenters/settings/settingsreadpresenter.h"
#include "app/presentation/presenters/settings/settingswritepresenter.h"
#include "device/devicesession.h"

namespace app::presentation::controllers
{
class PrimarySettingsController
{
public:
    struct ReadContext
    {
        device::DeviceSnapshot snapshot;
        app::ui::presenters::SettingsReadPresenter::Context presenterContext;
    };

    struct SettingsWriteContext
    {
        bool settingsTableOk = false;
        app::ui::presenters::SettingsWritePresenter::Context presenterContext;
    };

    std::optional<app::ui::presenters::SettingsReadPresenter::Result>
    BuildReadResult(const ReadContext& context) const;

    std::optional<app::ui::presenters::SettingsWritePresenter::Result>
    BuildSettingsWriteResult(const SettingsWriteContext& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H



