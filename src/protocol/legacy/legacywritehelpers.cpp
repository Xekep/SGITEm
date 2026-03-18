#include "protocol/legacy/legacywritehelpers.h"

#include <cstring>
#include <QtEndian>

namespace protocol::legacywritehelpers
{
namespace
{
void setU8(QByteArray& payload, int offset, uint8_t value)
{
    payload[offset] = static_cast<char>(value);
}

void setI8(QByteArray& payload, int offset, int8_t value)
{
    payload[offset] = static_cast<char>(value);
}

void setU16LE(QByteArray& payload, int offset, uint16_t value)
{
    const uint16_t le = qToLittleEndian(value);
    std::memcpy(payload.data() + offset, &le, sizeof(le));
}

void setF32LE(QByteArray& payload, int offset, float value)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t le = qToLittleEndian(bits);
    std::memcpy(payload.data() + offset, &le, sizeof(le));
}

uint8_t ToLegacyTypeByte(uint8_t sensorType, uint8_t deviceClass)
{
    uint8_t result = 0;
    result |= static_cast<uint8_t>(sensorType & 0x3);
    result |= static_cast<uint8_t>((deviceClass & 0x3) << 4);
    return result;
}
} // namespace

void ClearCalibrationFields(protocol::model::SgitemData& data)
{
    data.PGS0 = 0;
    data.uPGS0 = 0;
    data.PGS1 = 0;
    data.uPGS1 = 0;
    data.PGS2 = 0;
    data.uPGS2 = 0;
    data.A1 = 0;
    data.B1 = 0;
    data.A2 = 0;
    data.B2 = 0;
}

bool IsDecodedDataSane(const protocol::model::SgitemData& data)
{
    // Legacy payload does not carry a full modern field set; parser may set
    // non-critical bits in parseErrorMask for fields that are not used by
    // legacy write path. Do not block write solely on parseErrorMask.
    if (!(data.Type.SensorType == FLAG_CH4_TYPE || data.Type.SensorType == FLAG_CO_TYPE))
        return false;
    if (!(data.Type.DeviceClass == FLAG_DOMESTIC || data.Type.DeviceClass == FLAG_INDUSTRIAL))
        return false;
    return true;
}

QByteArray BuildPayload(const QByteArray& rawPayload,
                        const protocol::model::SgitemData& data,
                        std::optional<uint8_t> forcedNetAddr)
{
    QByteArray payload = rawPayload.size() == 90
        ? rawPayload
        : QByteArray(90, '\0');

    // Patch only writable/configuration fields; keep runtime/status bytes from
    // the last raw legacy frame to minimize corruption risk.
    setF32LE(payload, 8, static_cast<float>(data.P1));
    setF32LE(payload, 12, static_cast<float>(data.P2));
    setF32LE(payload, 16, static_cast<float>(data.Pr));
    setF32LE(payload, 20, static_cast<float>(data.PGS0));
    setF32LE(payload, 24, static_cast<float>(data.uPGS0));
    setF32LE(payload, 28, static_cast<float>(data.PGS1));
    setF32LE(payload, 32, static_cast<float>(data.uPGS1));
    setF32LE(payload, 36, static_cast<float>(data.PGS2));
    setF32LE(payload, 40, static_cast<float>(data.uPGS2));
    setF32LE(payload, 44, static_cast<float>(data.A1));
    setF32LE(payload, 48, static_cast<float>(data.B1));
    setF32LE(payload, 52, static_cast<float>(data.A2));
    setF32LE(payload, 56, static_cast<float>(data.B2));
    setI8(payload, 65, data.dT);
    setU16LE(payload, 68, data.Livecnt);
    setU16LE(payload, 70, data.P1cnt);
    setU16LE(payload, 72, data.P2cnt);
    setU16LE(payload, 74, data.Prcnt);
    setU16LE(payload, 76, data.tP1cnt);
    setU16LE(payload, 78, data.Snum);
    const uint8_t netAddr = forcedNetAddr.has_value() ? *forcedNetAddr : data.Nnum;
    setU8(payload, 80, netAddr);
    setU8(payload, 82, ToLegacyTypeByte(data.Type.SensorType, data.Type.DeviceClass));
    setU8(payload, 83, data.Valv ? 1 : 0);
    return payload;
}
} // namespace protocol::legacywritehelpers
