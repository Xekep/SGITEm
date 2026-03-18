#include "app/features/primarysettings/primarysettingsfeature.h"

namespace app::features::primarysettings
{
std::optional<PrimarySettingsFeature::ReadResult>
PrimarySettingsFeature::BuildReadResult(const ReadContext& context) const
{
    return controller_.BuildReadResult(context);
}

std::optional<PrimarySettingsFeature::WriteResult>
PrimarySettingsFeature::BuildSettingsWriteResult(const SettingsWriteContext& context) const
{
    return controller_.BuildSettingsWriteResult(context);
}

PrimarySettingsFeature::ValidationResult
PrimarySettingsFeature::Validate(const ValidationContext& context) const
{
    return app::presentation::presenters::SettingsValidationPresenter::Evaluate(context);
}

PrimarySettingsFeature::TempCompResult
PrimarySettingsFeature::ValidateTempComp(const TempCompContext& context) const
{
    return app::presentation::presenters::SettingsTempCompPresenter::Evaluate(context);
}
} // namespace app::features::primarysettings
