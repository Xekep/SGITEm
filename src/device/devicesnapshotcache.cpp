#include "device/devicesnapshotcache.h"

#include <QElapsedTimer>
#include <utility>

namespace device
{
namespace
{
void updateTripTiming(DeviceSnapshot& next, const DeviceSnapshot& previous)
{
    next.threshold2OrOverloadActive = next.data != nullptr &&
                                     (next.data->iFlags.Threshold2 || next.data->iFlags.Overload);
    if (!next.threshold2OrOverloadActive)
    {
        next.threshold2OrOverloadStartedMonotonicMs = 0;
        return;
    }

    if (previous.threshold2OrOverloadActive && previous.threshold2OrOverloadStartedMonotonicMs > 0)
    {
        next.threshold2OrOverloadStartedMonotonicMs = previous.threshold2OrOverloadStartedMonotonicMs;
        return;
    }

    QElapsedTimer timer;
    timer.start();
    next.threshold2OrOverloadStartedMonotonicMs = timer.msecsSinceReference();
}
} // namespace

DeviceSnapshotCache::Slot& DeviceSnapshotCache::EnsureSlot(int index)
{
    const auto position = static_cast<std::size_t>(index);
    if (position >= slots_.size())
        slots_.resize(position + 1);
    return slots_[position];
}

void DeviceSnapshotCache::RenewOperationToken(Slot& slot)
{
    slot.operationToken = nextOperationToken_++;
    slot.pendingRefresh.reset();
}

void DeviceSnapshotCache::DisconnectSlot(Slot& slot)
{
    slot.snapshot = DeviceSnapshot{};
    RenewOperationToken(slot);
}

DeviceSnapshotCache::ReadResult DeviceSnapshotCache::Read(int index)
{
    if (index < 0)
        return {};

    std::lock_guard lock(mutex_);
    auto& slot = EnsureSlot(index);
    ReadResult result{slot.snapshot, std::nullopt};
    if (slot.snapshot.state.Busy && !slot.pendingRefresh)
    {
        slot.pendingRefresh = slot.operationToken;
        result.refreshToken = slot.operationToken;
    }
    return result;
}

DeviceSnapshotCache::OperationToken DeviceSnapshotCache::MarkBusy(int index)
{
    if (index < 0)
        return 0;

    std::lock_guard lock(mutex_);
    auto& slot = EnsureSlot(index);
    RenewOperationToken(slot);
    slot.snapshot.state.Busy = true;
    slot.snapshot.state.lastWriteResult = domain::DeviceOpResult::Unknown;
    return slot.operationToken;
}

bool DeviceSnapshotCache::IsCurrentOperation(int index, OperationToken token) const
{
    if (index < 0)
        return false;

    std::lock_guard lock(mutex_);
    const auto position = static_cast<std::size_t>(index);
    return position < slots_.size() && slots_[position].operationToken == token;
}

bool DeviceSnapshotCache::PublishRefresh(int index, OperationToken token, DeviceSnapshot snapshot, bool mayRetry)
{
    if (index < 0)
        return false;

    std::lock_guard lock(mutex_);
    auto& slot = EnsureSlot(index);
    if (slot.operationToken != token)
        return false;

    updateTripTiming(snapshot, slot.snapshot);
    slot.snapshot = std::move(snapshot);
    const bool retry = slot.snapshot.state.Busy && mayRetry;
    slot.pendingRefresh = retry ? std::optional{token} : std::nullopt;
    return retry;
}

void DeviceSnapshotCache::ClearFailedRefresh(int index, OperationToken token)
{
    if (index < 0)
        return;

    std::lock_guard lock(mutex_);
    auto& slot = EnsureSlot(index);
    if (slot.pendingRefresh == token)
        slot.pendingRefresh.reset();
}

void DeviceSnapshotCache::MarkDisconnected(int index, bool protocolClosed)
{
    if (index < 0)
        return;

    std::lock_guard lock(mutex_);
    auto& slot = EnsureSlot(index);
    DisconnectSlot(slot);
    if (protocolClosed)
        slot.protocolOpen = false;
}

void DeviceSnapshotCache::MarkAllDisconnected(domain::DeviceOpResult interrupted)
{
    std::lock_guard lock(mutex_);
    for (auto& slot : slots_)
    {
        const bool busy = slot.snapshot.state.Busy;
        DisconnectSlot(slot);
        if (busy)
            slot.snapshot.state.lastWriteResult = interrupted;
        slot.protocolOpen = false;
    }
}

void DeviceSnapshotCache::MarkProtocolOpen(int index)
{
    if (index < 0)
        return;

    std::lock_guard lock(mutex_);
    EnsureSlot(index).protocolOpen = true;
}

bool DeviceSnapshotCache::IsProtocolOpen(int index, const std::atomic_bool& portOpen) const
{
    std::lock_guard lock(mutex_);
    const auto position = static_cast<std::size_t>(index);
    return portOpen.load(std::memory_order_acquire) && index >= 0 &&
           position < slots_.size() && slots_[position].protocolOpen;
}
} // namespace device
