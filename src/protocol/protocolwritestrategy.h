#ifndef PROTOCOLWRITESTRATEGY_H
#define PROTOCOLWRITESTRATEGY_H

#include "protocol/protocolregistry.h"

namespace protocol
{
class IProtocolCodec;
class ProtocolRegistry;

class ProtocolWriteStrategy
{
public:
    explicit ProtocolWriteStrategy(const ProtocolRegistry* registry = nullptr)
        : registry(registry)
    {
    }

    void BindRegistry(const ProtocolRegistry* value)
    {
        registry = value;
    }

    TransportChannel Resolve(const IProtocolCodec* activeCodec,
                             bool modernConnected,
                             bool legacyConnected) const;

private:
    const ProtocolRegistry* registry = nullptr;
};
} // namespace protocol

#endif // PROTOCOLWRITESTRATEGY_H

