#ifndef PROTOCOLREGISTRY_H
#define PROTOCOLREGISTRY_H

#include <vector>
#include <optional>

namespace protocol
{
class IProtocolCodec;

enum class TransportChannel
{
    ModernBus,
    LegacyBus
};

struct ProtocolRegistryEntry
{
    const IProtocolCodec* codec = nullptr;
    TransportChannel channel = TransportChannel::ModernBus;
    bool deprecated = false;
    int priority = 0;
};

class ProtocolRegistry
{
public:
    void Register(const ProtocolRegistryEntry& entry);
    std::vector<ProtocolRegistryEntry> BuildReadChain(bool preferDeprecated,
                                                      bool deprecatedEnabled) const;
    std::optional<TransportChannel> ResolveChannel(const IProtocolCodec* codec) const;

private:
    std::vector<ProtocolRegistryEntry> entries;
};
} // namespace protocol

#endif // PROTOCOLREGISTRY_H

