#ifndef FRESHREADSTATE_H
#define FRESHREADSTATE_H

#include <cstdint>
#include <optional>
#include <QByteArray>

#include "device/protocolinfo.h"

namespace protocol
{
class FreshReadState
{
public:
    void Reset();
    void RecordSuccess(uint8_t address, device::ActiveProtocol protocol);
    qint64 LastSuccessfulReadFor(uint8_t address) const;

    void StoreLegacyPayload(QByteArray payload);
    const QByteArray& LegacyPayload() const { return legacyPayload_; }
    bool HasLegacyWritePayloadFor(uint8_t address) const;

private:
    struct SuccessfulRead
    {
        uint8_t address;
        device::ActiveProtocol protocol;
        qint64 monotonicMs;
    };

    std::optional<SuccessfulRead> successfulRead_;
    QByteArray legacyPayload_;
};
} // namespace protocol

#endif // FRESHREADSTATE_H
