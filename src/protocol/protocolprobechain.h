#ifndef PROTOCOLPROBECHAIN_H
#define PROTOCOLPROBECHAIN_H

#include <vector>

namespace protocol
{
class IProtocolCodec;

struct ProbeDescriptor
{
    const IProtocolCodec* codec = nullptr;
    bool deprecated = false;
};

class ProtocolProbeChain
{
public:
    std::vector<ProbeDescriptor> BuildReadChain(bool preferDeprecated,
                                                bool deprecatedEnabled,
                                                const IProtocolCodec* modernCodec,
                                                const IProtocolCodec* deprecatedCodec) const;
};
} // namespace protocol

#endif // PROTOCOLPROBECHAIN_H
