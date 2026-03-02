#include "app/presentation/controllers/pollingfacade.h"

namespace app::ui::controllers
{
PollingFacade::PollingFacade(PollingOrchestrationController& orchestration)
    : orchestration_(orchestration)
{
}

void PollingFacade::Tick(const Context& context) const
{
    PollingOrchestrationController::SettingsContext settingsContext{
        context.portOpen,
        context.tabIndex == context.settingsTabIndex,
        context.settingsSessionIndex,
        context.settingsAddress,
        context.onTickSettings
    };
    orchestration_.HandleSettings(settingsContext);

    PollingOrchestrationController::RangeContext rangeContext{
        context.portOpen,
        context.tabIndex,
        context.workTabIndex,
        context.calibrationTabIndex,
        context.onTickInactiveTabs,
        context.onTickActiveTab
    };
    orchestration_.HandleRange(rangeContext);
}
} // namespace app::ui::controllers
