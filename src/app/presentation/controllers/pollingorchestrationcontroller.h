#ifndef APP_UI_CONTROLLERS_POLLINGORCHESTRATIONCONTROLLER_H
#define APP_UI_CONTROLLERS_POLLINGORCHESTRATIONCONTROLLER_H

#include <functional>

namespace app::ui::controllers
{
class PollingOrchestrationController
{
public:
    struct SettingsContext
    {
        bool portOpen = false;
        bool settingsTabActive = false;
        int sessionIndex = 0;
        int address = 0;
        std::function<void(bool, bool, int, int)> onTickSettings;
    };

    struct RangeContext
    {
        bool portOpen = false;
        int tabIndex = 0;
        int workTabIndex = 1;
        int calibrationTabIndex = 2;
        std::function<void(bool)> onTickInactiveTabs;
        std::function<void(bool, int)> onTickActiveTab;
    };

    void HandleSettings(const SettingsContext& context) const;
    void HandleRange(const RangeContext& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_POLLINGORCHESTRATIONCONTROLLER_H
