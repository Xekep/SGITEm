#include "app/presentation/controllers/primarysettingscontroller.h"

namespace app::ui::controllers
{
std::optional<app::ui::presenters::PrimarySettingsReadPresenter::Result>
PrimarySettingsController::BuildReadResult(const ReadContext& context) const
{
    const auto& state = context.snapshot.state;
    if (state.Busy || !state.Connected || !state.NoError)
        return std::nullopt;

    if (context.snapshot.data != nullptr)
    {
        return app::ui::presenters::PrimarySettingsReadPresenter::BuildFromDevice(
            context.presenterContext,
            *context.snapshot.data,
            context.snapshot.capabilities);
    }

    return app::ui::presenters::PrimarySettingsReadPresenter::BuildNoData(
        context.presenterContext);
}

std::optional<app::ui::presenters::PrimarySettingsWritePresenter::Result>
PrimarySettingsController::BuildSettingsWriteResult(const SettingsWriteContext& context) const
{
    if (!context.settingsTableOk)
        return std::nullopt;

    return app::ui::presenters::PrimarySettingsWritePresenter::Build(
        context.presenterContext);
}
} // namespace app::ui::controllers
