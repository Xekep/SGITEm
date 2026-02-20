#include "app/features/polling/pollingfeature.h"

namespace app::features::polling
{
void PollingFeature::TickSettings(SettingsContext& context) const
{
    engine_.TickSettings(context);
}

void PollingFeature::TickRange(RangeContext& context) const
{
    engine_.TickRange(context);
}
} // namespace app::features::polling
