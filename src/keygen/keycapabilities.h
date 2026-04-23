#ifndef KEYCAPABILITIES_H
#define KEYCAPABILITIES_H

#include <QtGlobal>

namespace app::keygen
{
using KeyCapabilitiesMask = quint32;

enum class KeyCapability : KeyCapabilitiesMask
{
    None = 0,
    SerialNumber = 1u << 0,
    Thresholds = 1u << 1,
    SensorResource = 1u << 2,
    SensorType = 1u << 3,
    DeviceClass = 1u << 4,
    SystemInfo = 1u << 5,
    TempThresholds = 1u << 6,
    TempCompensation = 1u << 7,
    Calibration = 1u << 8,
};

constexpr KeyCapabilitiesMask capabilityMask(KeyCapability capability)
{
    return static_cast<KeyCapabilitiesMask>(capability);
}

constexpr bool hasCapability(KeyCapabilitiesMask mask, KeyCapability capability)
{
    return (mask & capabilityMask(capability)) != 0;
}

inline void setCapability(KeyCapabilitiesMask& mask, KeyCapability capability, bool enabled)
{
    if (enabled)
        mask |= capabilityMask(capability);
    else
        mask &= ~capabilityMask(capability);
}
} // namespace app::keygen

#endif // KEYCAPABILITIES_H

