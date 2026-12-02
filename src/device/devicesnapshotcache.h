#ifndef DEVICESNAPSHOTCACHE_H
#define DEVICESNAPSHOTCACHE_H

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

#include "device/devicesnapshot.h"

namespace device
{
// Serializes snapshot publication with operation replacement and disconnection.
class DeviceSnapshotCache
{
public:
    using OperationToken = uint64_t;

    struct ReadResult
    {
        DeviceSnapshot snapshot;
        std::optional<OperationToken> refreshToken;
    };

    ReadResult Read(int index);
    OperationToken MarkBusy(int index);
    bool IsCurrentOperation(int index, OperationToken token) const;

    // Returns whether a retry is needed. An obsolete token leaves the cache unchanged.
    bool PublishRefresh(int index, OperationToken token, DeviceSnapshot snapshot, bool mayRetry);
    void ClearFailedRefresh(int index, OperationToken token);

    void MarkDisconnected(int index, bool protocolClosed = false);
    void MarkAllDisconnected(domain::DeviceOpResult interrupted = domain::DeviceOpResult::Unknown);
    void MarkProtocolOpen(int index);
    bool IsProtocolOpen(int index, const std::atomic_bool& portOpen) const;

private:
    struct Slot
    {
        DeviceSnapshot snapshot;
        OperationToken operationToken = 0;
        std::optional<OperationToken> pendingRefresh;
        bool protocolOpen = false;
    };

    // Callers hold mutex_ and pass a nonnegative index.
    Slot& EnsureSlot(int index);
    void RenewOperationToken(Slot& slot);
    void DisconnectSlot(Slot& slot);

    mutable std::mutex mutex_;
    std::vector<Slot> slots_;
    OperationToken nextOperationToken_ = 1;
};
} // namespace device

#endif // DEVICESNAPSHOTCACHE_H
