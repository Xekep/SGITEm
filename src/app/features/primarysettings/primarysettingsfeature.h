#ifndef APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H
#define APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H

#include <optional>

#include "app/presentation/controllers/primarysettingscontroller.h"
#include "app/presentation/presenters/settings/settingstempcomppresenter.h"
#include "app/presentation/presenters/settings/settingsvalidationpresenter.h"

namespace app::features::primarysettings
{
class PrimarySettingsFeature
{
public:
    using ReadContext = app::ui::controllers::PrimarySettingsController::ReadContext;
    using SettingsWriteContext = app::ui::controllers::PrimarySettingsController::SettingsWriteContext;

    using ReadResult = app::ui::presenters::SettingsReadPresenter::Result;
    using WriteResult = app::ui::presenters::SettingsWritePresenter::Result;
    using ValidationContext = app::ui::presenters::SettingsValidationPresenter::Context;
    using ValidationResult = app::ui::presenters::SettingsValidationPresenter::Result;
    using TempCompContext = app::ui::presenters::SettingsTempCompPresenter::Context;
    using TempCompResult = app::ui::presenters::SettingsTempCompPresenter::Result;

    std::optional<ReadResult> BuildReadResult(const ReadContext& context) const;
    std::optional<WriteResult> BuildSettingsWriteResult(const SettingsWriteContext& context) const;
    ValidationResult Validate(const ValidationContext& context) const;
    TempCompResult ValidateTempComp(const TempCompContext& context) const;

private:
    app::ui::controllers::PrimarySettingsController controller_;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H
