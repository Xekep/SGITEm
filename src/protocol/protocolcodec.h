#ifndef PROTOCOLCODEC_H
#define PROTOCOLCODEC_H

#include <QByteArray>
#include <QString>
#include "domain/sgitemdata.h"

namespace protocol
{
class IProtocolCodec
{
public:
    virtual ~IProtocolCodec() = default;
    virtual bool Decode(const QByteArray& payload, domain::SgitemData& data) const = 0;
    virtual bool IsModern() const = 0;
    virtual QString Name() const = 0;
    virtual bool IsDeprecated() const = 0;
};

class ModernProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, domain::SgitemData& data) const override;
    bool IsModern() const override { return true; }
    QString Name() const override { return "MODERN"; }
    bool IsDeprecated() const override { return false; }
};

class LegacyProtocolCodec final : public IProtocolCodec
{
public:
    bool Decode(const QByteArray& payload, domain::SgitemData& data) const override;
    bool IsModern() const override { return false; }
    QString Name() const override { return "LEGACY"; }
    bool IsDeprecated() const override { return true; }
};
} // namespace protocol

#endif // PROTOCOLCODEC_H


