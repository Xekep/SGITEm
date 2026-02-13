#include "protocol/protocolcodec.h"

#include <algorithm>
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

void fillFromLegacyBuffer(const QByteArray& payload, domain::SgitemData& out)
{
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

    domain::SgitemData::_eFlags eflags;
    eflags.Thresold1 = (flags2 >> 0) & 0x1;
    eflags.Thresold2 = (flags2 >> 1) & 0x1;
    eflags.TempThresold1 = (flags2 >> 2) & 0x1;
    eflags.TempThresold2 = (flags2 >> 3) & 0x1;
    eflags.SensorBroken = (flags2 >> 4) & 0x1;
    eflags.ValveOpened = (flags2 >> 5) & 0x1;
    eflags.ValveClosed = (flags2 >> 6) & 0x1;
    eflags.EndOfLife = (flags1 >> 0) & 0x1;
    out.eFlags = eflags;

    domain::SgitemData::_iFlags iflags;
    iflags.EndOfLife = (flags1 >> 0) & 0x1;
    iflags.Overlaod = (flags1 >> 1) & 0x1;
    iflags.SensorBroken = ((flags1 >> 2) & 0x1) || ((flags2 >> 4) & 0x1);
    iflags.EEPROMErr = (flags1 >> 3) & 0x1;
    iflags.Thresold1 = ((flags1 >> 4) & 0x1) || ((flags2 >> 0) & 0x1);
    iflags.Thresold2 = ((flags1 >> 5) & 0x1) || ((flags2 >> 1) & 0x1);
    iflags.ValveBroken = (flags1 >> 6) & 0x1;
    iflags.TempErr = (flags1 >> 7) & 0x1;
    iflags.TempThresold1 = (flags2 >> 2) & 0x1;
    iflags.TempThresold2 = (flags2 >> 3) & 0x1;
    iflags.ValveOpen = (flags2 >> 5) & 0x1;
    iflags.VavlveClosed = (flags2 >> 6) & 0x1;
    out.iFlags = iflags;

    out.rT = readI8(payload, 64);
    out.T = static_cast<int8_t>(readU8(payload, 81));
    out.U = numeric::fixed(readF32LE(payload, 0));
    out.rC = numeric::fixed(readF32LE(payload, 4));
    out.C = numeric::fixed(readF32LE(payload, 4));
    out.reserved2 = 0;
    out.reserved3 = 0;
    out.reserved4 = 0;
    out.reserved5 = 0;
    out.P1 = numeric::fixed(readF32LE(payload, 8));
    out.P2 = numeric::fixed(readF32LE(payload, 12));
    out.Pr = numeric::fixed(readF32LE(payload, 16));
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
    out.Type = domain::SgitemData::_Type::fromUINT8(readU8(payload, 82));
    out.Nnum = readU8(payload, 80);
    out.Valv = readU8(payload, valveOffset) ? 1 : 0;
    out.Snum = readU16LE(payload, 78);
    out.P1cnt = readU16LE(payload, 70);
    out.P2cnt = readU16LE(payload, 72);
    out.Prcnt = readU16LE(payload, 74);
    out.tP1cnt = readU16LE(payload, 76);
    out.tP2cnt = 0;
    out.Livecnt = readU16LE(payload, 68);
    out.PGS0 = numeric::fixed(readF32LE(payload, 20));
    out.uPGS0 = numeric::fixed(readF32LE(payload, 24));
    out.ID0 = domain::SgitemData::_ID::fromUINT16(0);
    out.D0 = domain::SgitemData::_Date::fromUINT16(0);
    out.A1 = numeric::fixed(readF32LE(payload, 44));
    out.B1 = numeric::fixed(readF32LE(payload, 48));
    out.PGS1 = numeric::fixed(readF32LE(payload, 28));
    out.uPGS1 = numeric::fixed(readF32LE(payload, 32));
    out.ID1 = domain::SgitemData::_ID::fromUINT16(0);
    out.D1 = domain::SgitemData::_Date::fromUINT16(0);
    out.A2 = numeric::fixed(readF32LE(payload, 52));
    out.B2 = numeric::fixed(readF32LE(payload, 56));
    out.PGS2 = numeric::fixed(readF32LE(payload, 36));
    out.uPGS2 = numeric::fixed(readF32LE(payload, 40));
    out.ID2 = domain::SgitemData::_ID::fromUINT16(0);
    out.D2 = domain::SgitemData::_Date::fromUINT16(0);
}
}

bool ModernProtocolCodec::Decode(const QByteArray& payload, domain::SgitemData& data) const
{
    if (payload.size() != SgitemDataSize)
        return false;

    data.fromByteArray(payload);
    return true;
}

bool LegacyProtocolCodec::Decode(const QByteArray& payload, domain::SgitemData& data) const
{
    if (payload.isEmpty() || payload.size() < 90)
        return false;

    fillFromLegacyBuffer(payload, data);
    return true;
}
} // namespace protocol

