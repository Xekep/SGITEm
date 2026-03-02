#ifndef APP_UI_CONTROLLERS_POLLINGFACADE_H
#define APP_UI_CONTROLLERS_POLLINGFACADE_H

#include <functional>

#include "app/presentation/controllers/pollingorchestrationcontroller.h"

namespace app::ui::controllers
{
class PollingFacade
{
public:
    struct Context
    {
        bool portOpen = false;
        int tabIndex = 0;
        int settingsTabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        int settingsSessionIndex = 0;
        int settingsAddress = 0;
        std::function<void(bool, bool, int, int)> onTickSettings;
        std::function<void(bool)> onTickInactiveTabs;
        std::function<void(bool, int)> onTickActiveTab;
    };

    explicit PollingFacade(PollingOrchestrationController& orchestration);
    void Tick(const Context& context) const;

private:
    PollingOrchestrationController& orchestration_;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_POLLINGFACADE_H
