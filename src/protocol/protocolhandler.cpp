#include "protocol/protocolhandler.h"

#include <memory>
#include "protocol/legacy/legacyprotocol.h"
#include "protocol/modern/modbusprotocol.h"

namespace protocol
{
namespace
{
class ProtocolHandlerBase : public IProtocolHandler
{
public:
    ProtocolHandlerBase(const IProtocolCodec& codec,
                        TransportChannel channel,
                        device::ActiveProtocol activeProtocol,
                        bool deprecated,
                        int priority,
                        const device::DeviceCapabilities& capabilities)
        : codec(codec),
          channel(channel),
          activeProtocol(activeProtocol),
          deprecated(deprecated),
          priority(priority),
          capabilities(capabilities)
    {
    }

    const IProtocolCodec& Codec() const override { return codec; }
    TransportChannel Channel() const override { return channel; }
    device::ActiveProtocol ActiveProtocol() const override { return activeProtocol; }
    bool IsDeprecated() const override { return deprecated; }
    int Priority() const override { return priority; }
    device::DeviceCapabilities Capabilities() const override { return capabilities; }

private:
    const IProtocolCodec& codec;
    TransportChannel channel;
    device::ActiveProtocol activeProtocol;
    bool deprecated = false;
    int priority = 0;
    device::DeviceCapabilities capabilities{};
};

class ModernProtocolHandler final : public ProtocolHandlerBase
{
public:
    ModernProtocolHandler(ModbusProtocol& modbus, ModernProtocolCodec& codec)
        : ProtocolHandlerBase(codec,
                              TransportChannel::ModernBus,
                              device::ActiveProtocol::Modern,
                              false,
                              0,
                              {true, true, true}),
          modbus(modbus)
    {
    }

    void StartRead(uint8_t slaveAddr) const override
    {
        modbus.SetSlaveAddr(slaveAddr);
        modbus.Read(1500, SgitemDataSize / 2);
    }

    ProtocolReadResult FinishRead(uint8_t /*slaveAddr*/, domain::SgitemData& data) const override
    {
        ProtocolReadResult result;
        if (modbus.Error() != NoError)
            return result;

        result.decoded = Codec().Decode(modbus.Result(), data);
        return result;
    }

    bool CanExecuteWrite(ProtocolWriteKind kind) const override
    {
        return kind == ProtocolWriteKind::RegisterWrite;
    }

    bool RequiresLegacyPayloadForConfigWrite() const override
    {
        return false;
    }

    ProtocolWriteRequest BuildConfigWriteRequest(const ProtocolConfigWriteData& data) const override
    {
        ProtocolWriteRequest request;
        request.kind = ProtocolWriteKind::RegisterWrite;
        request.startRegister = data.startRegister;
        request.registerValues = data.registerValues;
        return request;
    }

    void ExecuteWrite(const ProtocolWriteRequest& request, uint8_t /*slaveAddr*/) const override
    {
        if (!CanExecuteWrite(request.kind))
            return;
        modbus.WriteMultiple(request.startRegister, request.registerValues);
    }

private:
    ModbusProtocol& modbus;
};

class LegacyProtocolHandler final : public ProtocolHandlerBase
{
public:
    LegacyProtocolHandler(LegacyProtocol& legacy, LegacyProtocolCodec& codec)
        : ProtocolHandlerBase(codec,
                              TransportChannel::LegacyBus,
                              device::ActiveProtocol::Legacy,
                              true,
                              1,
                              {}),
          legacy(legacy)
    {
    }

    void StartRead(uint8_t slaveAddr) const override
    {
        legacy.ReadAllData(slaveAddr);
    }

    ProtocolReadResult FinishRead(uint8_t slaveAddr, domain::SgitemData& data) const override
    {
        ProtocolReadResult result;
        if (legacy.Error() != LegacyNoError)
            return result;

        const QByteArray raw = legacy.Result();
        result.decoded = Codec().Decode(raw, data);
        if (result.decoded && slaveAddr != 0 && data.Nnum != slaveAddr && data.Nnum != 0)
            result.decoded = false;
        if (result.decoded && raw.size() == 90)
            result.rawPayload = raw;
        return result;
    }

    bool CanExecuteWrite(ProtocolWriteKind kind) const override
    {
        return kind == ProtocolWriteKind::LegacyWriteAllData ||
               kind == ProtocolWriteKind::LegacyTempCorr ||
               kind == ProtocolWriteKind::LegacyResetCalibration;
    }

    bool RequiresLegacyPayloadForConfigWrite() const override
    {
        return true;
    }

    ProtocolWriteRequest BuildConfigWriteRequest(const ProtocolConfigWriteData& data) const override
    {
        ProtocolWriteRequest request;
        request.kind = ProtocolWriteKind::LegacyWriteAllData;
        request.payload = data.legacyPayload;
        return request;
    }

    void ExecuteWrite(const ProtocolWriteRequest& request, uint8_t slaveAddr) const override
    {
        if (!CanExecuteWrite(request.kind))
            return;

        switch (request.kind)
        {
        case ProtocolWriteKind::LegacyWriteAllData:
            legacy.WriteAllData(slaveAddr, request.payload);
            break;
        case ProtocolWriteKind::LegacyTempCorr:
            legacy.WriteTempCorr(slaveAddr, request.tempCorr);
            break;
        case ProtocolWriteKind::LegacyResetCalibration:
            legacy.ResetCalibration(slaveAddr);
            break;
        case ProtocolWriteKind::RegisterWrite:
        default:
            break;
        }
    }

private:
    LegacyProtocol& legacy;
};
} // namespace

std::unique_ptr<IProtocolHandler> CreateModernProtocolHandler(ModbusProtocol& modbus,
                                                              ModernProtocolCodec& codec)
{
    return std::make_unique<ModernProtocolHandler>(modbus, codec);
}

std::unique_ptr<IProtocolHandler> CreateLegacyProtocolHandler(LegacyProtocol& legacy,
                                                              LegacyProtocolCodec& codec)
{
    return std::make_unique<LegacyProtocolHandler>(legacy, codec);
}
} // namespace protocol
