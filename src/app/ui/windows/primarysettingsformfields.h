#ifndef APP_UI_TABS_PRIMARYSETTINGSFORMFIELDS_H
#define APP_UI_TABS_PRIMARYSETTINGSFORMFIELDS_H

namespace app::ui::tabs::primarysettingsform
{
inline constexpr int kPrimaryRowVersion = 0;
inline constexpr int kPrimaryRowAddress = 1;
inline constexpr int kPrimaryRowSerial = 2;
inline constexpr int kPrimaryRowThreshold1 = 3;
inline constexpr int kPrimaryRowThreshold2 = 4;
inline constexpr int kPrimaryRowOverload = 5;
inline constexpr int kPrimaryRowDeviceClass = 6;
inline constexpr int kPrimaryRowSensorType = 7;
inline constexpr int kPrimaryRowValveMode = 8;
inline constexpr int kPrimaryRowTempThreshold1 = 9;
inline constexpr int kPrimaryRowTempThreshold2 = 10;
inline constexpr int kPrimaryRowTCompTemp1 = 11;
inline constexpr int kPrimaryRowTCompTemp2 = 12;
inline constexpr int kPrimaryRowTCompTemp3 = 13;
inline constexpr int kPrimaryRowTCompCoeff1 = 14;
inline constexpr int kPrimaryRowTCompCoeff2 = 15;
inline constexpr int kPrimaryRowTCompCoeff3 = 16;
inline constexpr int kPrimaryRowTCompCoeff4 = 17;
inline constexpr int kPrimaryRowCount = 18;
inline constexpr int kDefaultTempThreshold1 = 40;
inline constexpr int kDefaultTempThreshold2 = 70;
inline constexpr int kDefaultTCompTemp1 = 13;
inline constexpr int kDefaultTCompTemp2 = 27;
inline constexpr int kDefaultTCompTemp3 = 40;
inline constexpr double kDefaultTCompCoeff1 = 1.0;
inline constexpr double kDefaultTCompCoeff2 = 0.915;
inline constexpr double kDefaultTCompCoeff3 = 0.9;
inline constexpr double kDefaultTCompCoeff4 = 1.075;
} // namespace app::ui::tabs::primarysettingsform

#endif // APP_UI_TABS_PRIMARYSETTINGSFORMFIELDS_H
