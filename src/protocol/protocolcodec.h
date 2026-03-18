#ifndef PROTOCOLCODEC_H
#define PROTOCOLCODEC_H

#include <QByteArray>
#include <QString>
#include "protocol/model/sgitempayload.h"

namespace protocol
{
class IProtocolCodec
{
public:
    virtual ~IProtocolCodec() = default;
    virtual bool Decode(const QByteArray& payload, protocol::model::SgitemData& data) const = 0;
};

class ModernProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, protocol::model::SgitemData& data) const override;
};

class LegacyProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, protocol::model::SgitemData& data) const override;
};
} // namespace protocol

#endif // PROTOCOLCODEC_H



