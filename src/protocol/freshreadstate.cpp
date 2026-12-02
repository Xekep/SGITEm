#include "protocol/freshreadstate.h"

#include <QElapsedTimer>
#include <utility>

namespace protocol
{
namespace
{
constexpr qsizetype kLegacyConfigPayloadSize = 90;
}

void FreshReadState::Reset()
{
    successfulRead_.reset();
    legacyPayload_.clear();
}

void FreshReadState::RecordSuccess(uint8_t address, device::ActiveProtocol protocol)
{
    QElapsedTimer timer;
    timer.start();
    successfulRead_ = SuccessfulRead{address, protocol, timer.msecsSinceReference()};
}

qint64 FreshReadState::LastSuccessfulReadFor(uint8_t address) const
{
    return successfulRead_ && successfulRead_->address == address ? successfulRead_->monotonicMs : 0;
}

void FreshReadState::StoreLegacyPayload(QByteArray payload)
{
    legacyPayload_ = std::move(payload);
}

bool FreshReadState::HasLegacyWritePayloadFor(uint8_t address) const
{
    // Address zero uses the last legacy payload for a broadcast write.
    // The decoded configuration may already contain an edited device address.
    return successfulRead_ && successfulRead_->protocol == device::ActiveProtocol::Legacy &&
           (address == 0 || successfulRead_->address == address) &&
           legacyPayload_.size() == kLegacyConfigPayloadSize;
}
} // namespace protocol
