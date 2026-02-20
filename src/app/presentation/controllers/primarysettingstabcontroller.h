#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSTABCONTROLLER_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSTABCONTROLLER_H

#include "app/presentation/controllers/primarysettingscoordinator.h"

namespace app::ui::controllers
{
class PrimarySettingsTabController
{
public:
    bool HandleWrite(const PrimarySettingsCoordinator::WriteContext& context) const;
    bool HandleRead(const PrimarySettingsCoordinator::ReadContext& context) const;
    void FinalizeRead(const PrimarySettingsCoordinator::FinalizeReadContext& context) const;
};
} // namespace app::ui::controllers

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSTABCONTROLLER_H
