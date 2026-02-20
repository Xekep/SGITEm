#ifndef APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H
#define APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H

#include <optional>

#include "app/presentation/controllers/primarysettingscontroller.h"
#include "app/presentation/presenters/primarysettingstempcomppresenter.h"
#include "app/presentation/presenters/primarysettingsvalidationpresenter.h"

namespace app::features::primarysettings
{
class PrimarySettingsFeature
{
public:
    using ReadContext = app::ui::controllers::PrimarySettingsController::ReadContext;
    using SettingsWriteContext = app::ui::controllers::PrimarySettingsController::SettingsWriteContext;

    using ReadResult = app::ui::presenters::PrimarySettingsReadPresenter::Result;
    using WriteResult = app::ui::presenters::PrimarySettingsWritePresenter::Result;
    using ValidationContext = app::ui::presenters::PrimarySettingsValidationPresenter::Context;
    using ValidationResult = app::ui::presenters::PrimarySettingsValidationPresenter::Result;
    using TempCompContext = app::ui::presenters::PrimarySettingsTempCompPresenter::Context;
    using TempCompResult = app::ui::presenters::PrimarySettingsTempCompPresenter::Result;

    std::optional<ReadResult> BuildReadResult(const ReadContext& context) const;
    std::optional<WriteResult> BuildSettingsWriteResult(const SettingsWriteContext& context) const;
    ValidationResult Validate(const ValidationContext& context) const;
    TempCompResult ValidateTempComp(const TempCompContext& context) const;

private:
    app::ui::controllers::PrimarySettingsController controller_;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGS_PRIMARYSETTINGSFEATURE_H
