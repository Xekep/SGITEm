#include "app/presentation/controllers/primarysettingscontroller.h"

namespace app::presentation::controllers
{
std::optional<app::ui::presenters::SettingsReadPresenter::Result>
PrimarySettingsController::BuildReadResult(const ReadContext& context) const
{
    const auto& state = context.snapshot.state;
    if (state.Busy || !state.Connected || !state.NoError)
        return std::nullopt;

    if (context.snapshot.data != nullptr)
    {
        return app::ui::presenters::SettingsReadPresenter::BuildFromDevice(
            context.presenterContext,
            *context.snapshot.data,
            context.snapshot.capabilities);
    }

    return app::ui::presenters::SettingsReadPresenter::BuildNoData(
        context.presenterContext);
}

std::optional<app::ui::presenters::SettingsWritePresenter::Result>
PrimarySettingsController::BuildSettingsWriteResult(const SettingsWriteContext& context) const
{
    if (!context.settingsTableOk)
        return std::nullopt;

    return app::ui::presenters::SettingsWritePresenter::Build(
        context.presenterContext);
}
} // namespace app::presentation::controllers


