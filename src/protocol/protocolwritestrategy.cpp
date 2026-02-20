#include "protocol/protocolwritestrategy.h"

#include "protocol/protocolcodec.h"

namespace protocol
{
TransportChannel ProtocolWriteStrategy::Resolve(const IProtocolCodec* activeCodec,
                                                bool modernConnected,
                                                bool legacyConnected) const
{
    if (legacyConnected)
        return TransportChannel::LegacyBus;
    if (modernConnected)
        return TransportChannel::ModernBus;

    if (registry != nullptr)
    {
        const auto channel = registry->ResolveChannel(activeCodec);
        if (channel.has_value())
            return *channel;
    }

    if (activeCodec != nullptr && activeCodec->IsDeprecated())
        return TransportChannel::LegacyBus;
    return TransportChannel::ModernBus;
}
} // namespace protocol

