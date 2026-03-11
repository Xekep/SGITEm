#ifndef PROTOCOLREADCYCLE_H
#define PROTOCOLREADCYCLE_H

#include <array>
#include <vector>
#include "protocol/protocolcodec.h"
#include "protocol/protocoltransport.h"

namespace protocol
{
class ProtocolReadCycle
{
public:
    struct Candidate
    {
        const IProtocolCodec* codec = nullptr;
        TransportChannel channel = TransportChannel::ModernBus;
        bool deprecated = false;
        int priority = 0;
    };

    void Reset();
    void Begin(const std::vector<Candidate>& candidates,
               const IProtocolCodec* currentCodec,
               bool legacyConnected,
               bool modernConnected,
               bool legacyFallbackEnabled);
    const Candidate* StartFirst();
    const Candidate* StartNext();
    const Candidate* Active() const;
    bool InProgress() const;
    bool IsActiveChannel(TransportChannel channel) const;

private:
    std::array<Candidate, 4> order{};
    int count = 0;
    int activeIndex = -1;
    bool inProgress = false;
};
} // namespace protocol

#endif // PROTOCOLREADCYCLE_H
