#include "app/presentation/controllers/primarysettingscontroller.h"

namespace app::presentation::settings
{
std::optional<app::presentation::settings::SettingsReadPresenter::Result>
PrimarySettingsController::BuildReadResult(const ReadContext& context) const
{
    const auto& state = context.snapshot.state;
    if (state.Busy || !state.Connected || !state.NoError)
        return std::nullopt;

    if (context.snapshot.data != nullptr)
    {
        return app::presentation::settings::SettingsReadPresenter::BuildFromDevice(
            context.presenterContext,
            *context.snapshot.data,
            context.snapshot.capabilities);
    }

    return app::presentation::settings::SettingsReadPresenter::BuildNoData(
        context.presenterContext);
}

std::optional<app::presentation::settings::SettingsWritePresenter::Result>
PrimarySettingsController::BuildSettingsWriteResult(const SettingsWriteContext& context) const
{
    if (!context.settingsTableOk)
        return std::nullopt;

    return app::presentation::settings::SettingsWritePresenter::Build(
        context.presenterContext);
}
} // namespace app::presentation::settings


