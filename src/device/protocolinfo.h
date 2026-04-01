#ifndef PROTOCOLINFO_H
#define PROTOCOLINFO_H

namespace device
{
enum class ActiveProtocol
{
    Unknown,
    Modern,
    Legacy
};

enum class WriteScope
{
    AddressedPerDevice,
    BroadcastPerBus
};

struct DeviceCapabilities
{
    bool supportsTempCompWrite = false;
    bool supportsExtendedSystemInfo = false;
    bool supportsTempThresholds = false;
};
} // namespace device

#endif // PROTOCOLINFO_H
