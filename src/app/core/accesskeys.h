#ifndef APP_CORE_ACCESSKEYS_H
#define APP_CORE_ACCESSKEYS_H

#include <QString>

namespace app::core::access_keys
{
inline const QString kSerialNumber = QStringLiteral("sn");
inline const QString kThresholds = QStringLiteral("Thresholds");
inline const QString kSensorResource = QStringLiteral("sensorresource");
inline const QString kSensorType = QStringLiteral("sensortype");
inline const QString kDeviceClass = QStringLiteral("deviceclass");
inline const QString kSystemInfo = QStringLiteral("sysinfo");
inline const QString kCalibration = QStringLiteral("calibration");
inline const QString kTempComp = QStringLiteral("tcomp");
inline const QString kTempThresholds = QStringLiteral("tThresholds");
} // namespace app::core::access_keys

#endif // APP_CORE_ACCESSKEYS_H

