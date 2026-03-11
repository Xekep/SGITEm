#ifndef PROTOCOLHANDLER_H
#define PROTOCOLHANDLER_H

#include <memory>
#include <QByteArray>
#include <vector>
#include "device/protocolinfo.h"
#include "domain/sgitemdata.h"
#include "protocol/protocolcodec.h"
#include "protocol/protocoltransport.h"

namespace protocol
{
class ModbusProtocol;
class LegacyProtocol;
class ModernProtocolCodec;
class LegacyProtocolCodec;

struct ProtocolReadResult
{
    bool decoded = false;
    QByteArray rawPayload;
};

enum class ProtocolWriteKind
{
    RegisterWrite,
    LegacyWriteAllData,
    LegacyTempCorr,
    LegacyResetCalibration
};

struct ProtocolWriteRequest
{
    ProtocolWriteKind kind = ProtocolWriteKind::RegisterWrite;
    uint16_t startRegister = 0;
    std::vector<uint16_t> registerValues;
    QByteArray payload;
    int8_t tempCorr = 0;
};

struct ProtocolConfigWriteData
{
    uint16_t startRegister = 0;
    std::vector<uint16_t> registerValues;
    QByteArray legacyPayload;
};

class IProtocolHandler
{
public:
    virtual ~IProtocolHandler() = default;
    virtual const IProtocolCodec& Codec() const = 0;
    virtual TransportChannel Channel() const = 0;
    virtual device::ActiveProtocol ActiveProtocol() const = 0;
    virtual bool IsDeprecated() const = 0;
    virtual int Priority() const = 0;
    virtual device::DeviceCapabilities Capabilities() const = 0;
    virtual void StartRead(uint8_t slaveAddr) const = 0;
    virtual ProtocolReadResult FinishRead(uint8_t slaveAddr, domain::SgitemData& data) const = 0;
    virtual bool CanExecuteWrite(ProtocolWriteKind kind) const = 0;
    virtual bool RequiresLegacyPayloadForConfigWrite() const = 0;
    virtual ProtocolWriteRequest BuildConfigWriteRequest(const ProtocolConfigWriteData& data) const = 0;
    virtual void ExecuteWrite(const ProtocolWriteRequest& request, uint8_t slaveAddr) const = 0;
};

std::unique_ptr<IProtocolHandler> CreateModernProtocolHandler(ModbusProtocol& modbus,
                                                              ModernProtocolCodec& codec);
std::unique_ptr<IProtocolHandler> CreateLegacyProtocolHandler(LegacyProtocol& legacy,
                                                              LegacyProtocolCodec& codec);
} // namespace protocol

#endif // PROTOCOLHANDLER_H
