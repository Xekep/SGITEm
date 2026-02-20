#include "protocol/protocolregistry.h"

#include <algorithm>

namespace protocol
{
void ProtocolRegistry::Register(const ProtocolRegistryEntry& entry)
{
    if (entry.codec == nullptr)
        return;

    const auto it = std::find_if(entries.begin(), entries.end(),
                                 [&entry](const ProtocolRegistryEntry& current) {
                                     return current.codec == entry.codec;
                                 });
    if (it != entries.end())
        *it = entry;
    else
        entries.push_back(entry);
}

std::vector<ProtocolRegistryEntry> ProtocolRegistry::BuildReadChain(bool preferDeprecated,
                                                                    bool deprecatedEnabled) const
{
    std::vector<ProtocolRegistryEntry> filtered;
    filtered.reserve(entries.size());

    for (const auto& entry : entries)
    {
        if (entry.codec == nullptr)
            continue;
        if (entry.deprecated && !deprecatedEnabled)
            continue;
        filtered.push_back(entry);
    }

    std::stable_sort(filtered.begin(), filtered.end(),
                     [preferDeprecated](const ProtocolRegistryEntry& lhs, const ProtocolRegistryEntry& rhs) {
                         const int lhsGroup = (lhs.deprecated == preferDeprecated) ? 0 : 1;
                         const int rhsGroup = (rhs.deprecated == preferDeprecated) ? 0 : 1;
                         if (lhsGroup != rhsGroup)
                             return lhsGroup < rhsGroup;
                         return lhs.priority < rhs.priority;
                     });

    return filtered;
}

std::optional<TransportChannel> ProtocolRegistry::ResolveChannel(const IProtocolCodec* codec) const
{
    if (codec == nullptr)
        return std::nullopt;

    const auto it = std::find_if(entries.begin(), entries.end(),
                                 [codec](const ProtocolRegistryEntry& entry) {
                                     return entry.codec == codec;
                                 });
    if (it == entries.end())
        return std::nullopt;
    return it->channel;
}
} // namespace protocol

