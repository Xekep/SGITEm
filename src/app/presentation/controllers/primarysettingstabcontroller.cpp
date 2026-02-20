#include "app/presentation/controllers/primarysettingstabcontroller.h"

namespace app::ui::controllers
{
bool PrimarySettingsTabController::HandleWrite(const PrimarySettingsCoordinator::WriteContext& context) const
{
    PrimarySettingsCoordinator coordinator;
    return coordinator.HandleWrite(context);
}

bool PrimarySettingsTabController::HandleRead(const PrimarySettingsCoordinator::ReadContext& context) const
{
    PrimarySettingsCoordinator coordinator;
    return coordinator.HandleRead(context);
}

void PrimarySettingsTabController::FinalizeRead(
    const PrimarySettingsCoordinator::FinalizeReadContext& context) const
{
    PrimarySettingsCoordinator coordinator;
    coordinator.FinalizeRead(context);
}
} // namespace app::ui::controllers
