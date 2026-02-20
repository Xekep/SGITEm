#include "app/presentation/controllers/pollingorchestrationcontroller.h"

namespace app::ui::controllers
{
void PollingOrchestrationController::HandleSettings(const SettingsContext& context) const
{
    if (context.onTickSettings)
        context.onTickSettings(context.portOpen, context.settingsTabActive, context.sessionIndex, context.address);
}

void PollingOrchestrationController::HandleRange(const RangeContext& context) const
{
    const bool pollingTabActive = context.tabIndex == context.workTabIndex ||
                                  context.tabIndex == context.calibrationTabIndex;
    if (!pollingTabActive)
    {
        if (context.onTickInactiveTabs)
            context.onTickInactiveTabs(context.portOpen);
        return;
    }

    if (context.onTickActiveTab)
        context.onTickActiveTab(context.portOpen, context.tabIndex);
}
} // namespace app::ui::controllers
