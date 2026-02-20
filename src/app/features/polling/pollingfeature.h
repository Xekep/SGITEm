#ifndef APP_FEATURES_POLLING_POLLINGFEATURE_H
#define APP_FEATURES_POLLING_POLLINGFEATURE_H

#include "app/presentation/controllers/pollingenginecontroller.h"

namespace app::features::polling
{
class PollingFeature
{
public:
    using SettingsContext = app::ui::controllers::PollingEngineController::SettingsContext;
    using RangeContext = app::ui::controllers::PollingEngineController::RangeContext;

    void TickSettings(SettingsContext& context) const;
    void TickRange(RangeContext& context) const;

private:
    app::ui::controllers::PollingEngineController engine_;
};
} // namespace app::features::polling

#endif // APP_FEATURES_POLLING_POLLINGFEATURE_H
