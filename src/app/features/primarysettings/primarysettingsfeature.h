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
    using ReadContext = app::presentation::settings::PrimarySettingsController::ReadContext;
    using SettingsWriteContext = app::presentation::settings::PrimarySettingsController::SettingsWriteContext;

    using ReadResult = app::presentation::settings::SettingsReadPresenter::Result;
    using WriteResult = app::presentation::settings::SettingsWritePresenter::Result;
    using ValidationContext = app::presentation::settings::SettingsValidationPresenter::Context;
    using ValidationResult = app::presentation::settings::SettingsValidationPresenter::Result;
    using TempCompContext = app::presentation::settings::SettingsTempCompPresenter::Context;
    using TempCompResult = app::presentation::settings::SettingsTempCompPresenter::Result;

    std::optional<ReadResult> BuildReadResult(const ReadContext& context) const;
    std::optional<WriteResult> BuildSettingsWriteResult(const SettingsWriteContext& context) const;
    ValidationResult Validate(const ValidationContext& context) const;
    TempCompResult ValidateTempComp(const TempCompContext& context) const;

private:
    app::presentation::settings::PrimarySettingsController controller_;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H
