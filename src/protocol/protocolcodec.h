#ifndef PROTOCOLCODEC_H
#define PROTOCOLCODEC_H

#include <QByteArray>
#include "domain/sgitemdata.h"

namespace protocol
{
class IProtocolCodec
{
public:
    virtual ~IProtocolCodec() = default;
    virtual bool Decode(const QByteArray& payload, domain::SgitemData& data) const = 0;
    virtual bool IsModern() const = 0;
};

class ModernProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, domain::SgitemData& data) const override;
    bool IsModern() const override { return true; }
};

class LegacyProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, domain::SgitemData& data) const override;
    bool IsModern() const override { return false; }
};
} // namespace protocol

#endif // PROTOCOLCODEC_H


