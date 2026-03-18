#include "protocol/protocolcodec.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <QtEndian>

namespace protocol
{
namespace
{
uint8_t readU8(const QByteArray& payload, int offset)
{
    return static_cast<uint8_t>(payload.at(offset));
}

int8_t readI8(const QByteArray& payload, int offset)
{
    return static_cast<int8_t>(payload.at(offset));
}

uint16_t readU16LE(const QByteArray& payload, int offset)
{
    const auto* src = reinterpret_cast<const uchar*>(payload.constData() + offset);
    return qFromLittleEndian<uint16_t>(src);
}

float readF32LE(const QByteArray& payload, int offset)
{
    const auto* src = reinterpret_cast<const uchar*>(payload.constData() + offset);
    const uint32_t bits = qFromLittleEndian<uint32_t>(src);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

numeric::fixed readFixedSafe(const QByteArray& payload,
                             int offset,
                             uint32_t* parseErrorMask = nullptr,
                             protocol::model::SgitemData::ParseError parseErrorBit = protocol::model::SgitemData::ParseErrorNone)
{
    const float value = readF32LE(payload, offset);
    auto markError = [parseErrorMask, parseErrorBit]() {
        if (parseErrorMask != nullptr && parseErrorBit != protocol::model::SgitemData::ParseErrorNone)
            *parseErrorMask |= static_cast<uint32_t>(parseErrorBit);
    };

    if (!std::isfinite(value))
    {
        markError();
        return numeric::fixed(0);
    }
    if (value > static_cast<float>(numeric::fixed::MaxValue) ||
        value < static_cast<float>(numeric::fixed::MinValue))
    {
        markError();
        return numeric::fixed(0);
    }

    try
    {
        return numeric::fixed(value);
    }
    catch (...)
    {
        markError();
        return numeric::fixed(0);
    }
}

void fillFromLegacyBuffer(const QByteArray& payload, protocol::model::SgitemData& out)
{
    out.parseErrorMask = protocol::model::SgitemData::ParseErrorNone;
    const bool isLegacy91 = payload.size() >= 91;
    const int flags1Offset = isLegacy91 ? 87 : 86;
    const int flags2Offset = flags1Offset + 1;
    const int vMajOffset = flags2Offset + 1;
    const int vMinOffset = vMajOffset + 1;
    const int valveOffset = isLegacy91 ? 84 : 83;

    out.vBuild = 0;
    out.vMaj = payload.size() > vMajOffset ? readU8(payload, vMajOffset) : 0;
    out.vMin = payload.size() > vMinOffset ? readU8(payload, vMinOffset) : 0;
    out.reserved1 = 0;

    const uint8_t flags1 = payload.size() > flags1Offset ? readU8(payload, flags1Offset) : 0;
    const uint8_t flags2 = payload.size() > flags2Offset ? readU8(payload, flags2Offset) : 0;

    protocol::model::SgitemData::_eFlags eflags;
    eflags.Threshold1 = (flags2 >> 0) & 0x1;
    eflags.Threshold2 = (flags2 >> 1) & 0x1;
    eflags.TempThreshold1 = (flags2 >> 2) & 0x1;
    eflags.TempThreshold2 = (flags2 >> 3) & 0x1;
    eflags.SensorBroken = (flags2 >> 4) & 0x1;
    eflags.ValveOpened = (flags2 >> 5) & 0x1;
    eflags.ValveClosed = (flags2 >> 6) & 0x1;
    eflags.EndOfLife = (flags1 >> 0) & 0x1;
    out.eFlags = eflags;

    protocol::model::SgitemData::_iFlags iflags;
    iflags.EndOfLife = (flags1 >> 0) & 0x1;
    iflags.Overload = (flags1 >> 1) & 0x1;
    iflags.SensorBroken = ((flags1 >> 2) & 0x1) || ((flags2 >> 4) & 0x1);
    iflags.EEPROMErr = (flags1 >> 3) & 0x1;
    iflags.Threshold1 = ((flags1 >> 4) & 0x1) || ((flags2 >> 0) & 0x1);
    iflags.Threshold2 = ((flags1 >> 5) & 0x1) || ((flags2 >> 1) & 0x1);
    iflags.ValveBroken = (flags1 >> 6) & 0x1;
    iflags.TempErr = (flags1 >> 7) & 0x1;
    iflags.TempThreshold1 = (flags2 >> 2) & 0x1;
    iflags.TempThreshold2 = (flags2 >> 3) & 0x1;
    iflags.ValveOpen = (flags2 >> 5) & 0x1;
    iflags.ValveClosed = (flags2 >> 6) & 0x1;
    out.iFlags = iflags;

    out.rT = readI8(payload, 64);
    out.T = static_cast<int8_t>(readU8(payload, 81));
    out.U = readFixedSafe(payload, 0, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorU);
    out.rC = readFixedSafe(payload, 4, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorRC);
    out.C = readFixedSafe(payload, 4, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorC);
    out.reserved2 = 0;
    out.reserved3 = 0;
    out.reserved4 = 0;
    out.reserved5 = 0;
    out.P1 = readFixedSafe(payload, 8, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorP1);
    out.P2 = readFixedSafe(payload, 12, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorP2);
    out.Pr = readFixedSafe(payload, 16, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorPr);
    out.tP1 = 40;
    out.tP2 = 70;
    out.dT = readI8(payload, 65);
    out.reserved6 = 0;
    out.tcC0 = 0;
    out.tcC1 = 0;
    out.tcC2 = 0;
    out.tcC3 = 0;
    out.tcT0 = 0;
    out.tcT1 = 0;
    out.tcT2 = 0;
    out.Type = protocol::model::SgitemData::_Type::fromUINT8(readU8(payload, 82));
    out.Nnum = readU8(payload, 80);
    out.Valv = readU8(payload, valveOffset) ? 1 : 0;
    out.Snum = readU16LE(payload, 78);
    out.P1cnt = readU16LE(payload, 70);
    out.P2cnt = readU16LE(payload, 72);
    out.Prcnt = readU16LE(payload, 74);
    out.tP1cnt = readU16LE(payload, 76);
    out.tP2cnt = 0;
    out.Livecnt = readU16LE(payload, 68);
    out.PGS0 = readFixedSafe(payload, 20, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorPGS0);
    out.uPGS0 = readFixedSafe(payload, 24, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorUPGS0);
    out.ID0 = protocol::model::SgitemData::_ID::fromUINT16(0);
    out.D0 = protocol::model::SgitemData::_Date::fromUINT16(0);
    out.A1 = readFixedSafe(payload, 44, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorA1);
    out.B1 = readFixedSafe(payload, 48, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorB1);
    out.PGS1 = readFixedSafe(payload, 28, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorPGS1);
    out.uPGS1 = readFixedSafe(payload, 32, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorUPGS1);
    out.ID1 = protocol::model::SgitemData::_ID::fromUINT16(0);
    out.D1 = protocol::model::SgitemData::_Date::fromUINT16(0);
    out.A2 = readFixedSafe(payload, 52, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorA2);
    out.B2 = readFixedSafe(payload, 56, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorB2);
    out.PGS2 = readFixedSafe(payload, 36, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorPGS2);
    out.uPGS2 = readFixedSafe(payload, 40, &out.parseErrorMask, protocol::model::SgitemData::ParseErrorUPGS2);
    out.ID2 = protocol::model::SgitemData::_ID::fromUINT16(0);
    out.D2 = protocol::model::SgitemData::_Date::fromUINT16(0);
}
}

bool ModernProtocolCodec::Decode(const QByteArray& payload, protocol::model::SgitemData& data) const
{
    if (payload.size() != SgitemDataSize)
        return false;

    data.fromByteArray(payload);
    data.parseErrorMask = protocol::model::SgitemData::ParseErrorNone;
    return true;
}

bool LegacyProtocolCodec::Decode(const QByteArray& payload, protocol::model::SgitemData& data) const
{
    if (payload.isEmpty() || payload.size() < 90)
        return false;

    try
    {
        fillFromLegacyBuffer(payload, data);
        return true;
    }
    catch (...)
    {
        return false;
    }
}
} // namespace protocol


