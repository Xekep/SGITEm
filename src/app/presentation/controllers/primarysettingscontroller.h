#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H

#include <optional>

#include "app/presentation/presenters/primarysettingsreadpresenter.h"
#include "app/presentation/presenters/primarysettingswritepresenter.h"
#include "device/devicesession.h"

namespace app::ui::controllers
{
class PrimarySettingsController
{
public:
    struct ReadContext
    {
        device::DeviceSnapshot snapshot;
        app::ui::presenters::PrimarySettingsReadPresenter::Context presenterContext;
    };

    struct SettingsWriteContext
    {
        bool settingsTableOk = false;
        app::ui::presenters::PrimarySettingsWritePresenter::Context presenterContext;
    };

    std::optional<app::ui::presenters::PrimarySettingsReadPresenter::Result>
    BuildReadResult(const ReadContext& context) const;

    std::optional<app::ui::presenters::PrimarySettingsWritePresenter::Result>
    BuildSettingsWriteResult(const SettingsWriteContext& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSCONTROLLER_H
