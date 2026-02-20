#include "protocol/protocolprobechain.h"
#include "protocol/protocolcodec.h"

namespace protocol
{
std::vector<ProbeDescriptor> ProtocolProbeChain::BuildReadChain(bool preferDeprecated,
                                                                bool deprecatedEnabled,
                                                                const IProtocolCodec* modernCodec,
                                                                const IProtocolCodec* deprecatedCodec) const
{
    std::vector<ProbeDescriptor> result;
    result.reserve(2);

    auto append = [&result, deprecatedEnabled](const ProbeDescriptor& descriptor) {
        if (descriptor.codec == nullptr)
            return;
        if (descriptor.deprecated && !deprecatedEnabled)
            return;
        result.push_back(descriptor);
    };

    const ProbeDescriptor modern{modernCodec, false};
    const ProbeDescriptor deprecated{deprecatedCodec, true};

    if (preferDeprecated)
    {
        append(deprecated);
        append(modern);
    }
    else
    {
        append(modern);
        append(deprecated);
    }

    return result;
}
} // namespace protocol
