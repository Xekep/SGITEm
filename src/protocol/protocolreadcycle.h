#ifndef PROTOCOLREADCYCLE_H
#define PROTOCOLREADCYCLE_H

#include <array>
#include <vector>

namespace protocol
{
class IProtocolHandler;

class ProtocolReadCycle
{
public:
    struct Candidate
    {
        const IProtocolHandler* handler = nullptr;
    };

    void Reset();
    void Begin(const std::vector<Candidate>& candidates,
               const IProtocolHandler* currentHandler,
               bool legacyConnected,
               bool modernConnected,
               bool legacyFallbackEnabled);
    const Candidate* StartFirst();
    const Candidate* StartNext();
    const Candidate* Active() const;
    bool InProgress() const;
    bool IsActive(const IProtocolHandler* handler) const;

private:
    std::array<Candidate, 4> order{};
    int count = 0;
    int activeIndex = -1;
    bool inProgress = false;
};
} // namespace protocol

#endif // PROTOCOLREADCYCLE_H
