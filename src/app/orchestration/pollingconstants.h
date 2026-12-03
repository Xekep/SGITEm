#ifndef APP_ORCHESTRATION_POLLINGCONSTANTS_H
#define APP_ORCHESTRATION_POLLINGCONSTANTS_H

#include "domain/sensordiscovery.h"

namespace app::orchestration::polling
{
inline constexpr int kSettingsTabIndex = 0;
inline constexpr int kWorkTabIndex = 1;
inline constexpr int kCalibrationTabIndex = 2;
inline constexpr int kWorkDeviceCount = domain::sensor_discovery::kLastAddress;
inline constexpr int kCalibrationDeviceCount = kWorkDeviceCount;
inline constexpr int kDedicatedDeviceSessionIndex = kWorkDeviceCount;
inline constexpr int kPollDriverTickMs = 15;
} // namespace app::orchestration::polling

#endif // APP_ORCHESTRATION_POLLINGCONSTANTS_H
