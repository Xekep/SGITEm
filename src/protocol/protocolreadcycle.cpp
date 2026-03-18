#include "protocol/protocolreadcycle.h"

#include <algorithm>
#include "protocol/protocolhandler.h"

namespace protocol
{
void ProtocolReadCycle::Reset()
{
    count = 0;
    activeIndex = -1;
    inProgress = false;
}

void ProtocolReadCycle::Begin(const std::vector<Candidate>& candidates,
                              const IProtocolHandler* currentHandler,
                              bool legacyConnected,
                              bool modernConnected,
                              bool legacyFallbackEnabled)
{
    Reset();

    const bool preferDeprecated =
        legacyConnected || (currentHandler != nullptr && currentHandler->IsDeprecated() && !modernConnected);

    std::vector<Candidate> filtered;
    filtered.reserve(candidates.size());
    for (const auto& candidate : candidates)
    {
        if (candidate.handler == nullptr)
            continue;
        if (candidate.handler->IsDeprecated() && !legacyFallbackEnabled)
            continue;
        filtered.push_back(candidate);
    }

    std::stable_sort(filtered.begin(), filtered.end(),
                     [preferDeprecated](const Candidate& lhs, const Candidate& rhs) {
                         const int lhsGroup = (lhs.handler->IsDeprecated() == preferDeprecated) ? 0 : 1;
                         const int rhsGroup = (rhs.handler->IsDeprecated() == preferDeprecated) ? 0 : 1;
                         if (lhsGroup != rhsGroup)
                             return lhsGroup < rhsGroup;
                         return lhs.handler->Priority() < rhs.handler->Priority();
                     });

    count = std::min<int>(static_cast<int>(filtered.size()), static_cast<int>(order.size()));
    for (int i = 0; i < count; ++i)
        order[static_cast<size_t>(i)] = filtered[static_cast<size_t>(i)];
    inProgress = (count > 0);
}

const ProtocolReadCycle::Candidate* ProtocolReadCycle::StartFirst()
{
    if (count <= 0)
        return nullptr;
    activeIndex = 0;
    return &order[0];
}

const ProtocolReadCycle::Candidate* ProtocolReadCycle::StartNext()
{
    if (!inProgress)
        return nullptr;

    const int nextIndex = activeIndex + 1;
    if (nextIndex < 0 || nextIndex >= count)
        return nullptr;

    activeIndex = nextIndex;
    return &order[static_cast<size_t>(activeIndex)];
}

const ProtocolReadCycle::Candidate* ProtocolReadCycle::Active() const
{
    if (!inProgress || activeIndex < 0 || activeIndex >= count)
        return nullptr;
    return &order[static_cast<size_t>(activeIndex)];
}

bool ProtocolReadCycle::InProgress() const
{
    return inProgress;
}

bool ProtocolReadCycle::IsActive(const IProtocolHandler* handler) const
{
    const auto* candidate = Active();
    return candidate != nullptr && candidate->handler == handler;
}
} // namespace protocol
