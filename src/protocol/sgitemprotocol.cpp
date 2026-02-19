#include "protocol/sgitemprotocol.h"
#include <QDate>
#include <algorithm>
#include <cstring>
#include <QtEndian>

namespace protocol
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

uint8_t toLegacyTypeByte(const domain::SgitemData::_Type& type)
{
    uint8_t result = 0;
    result |= static_cast<uint8_t>(type.SensorType & 0x3);
    result |= static_cast<uint8_t>((type.DeviceClass & 0x3) << 4);
    return result;
}

void clearCalibrationFields(domain::SgitemData& data)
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
}

SgitemProtocol::~SgitemProtocol()
{
    CloseProtocol();
}

bool SgitemProtocol::OpenProtocol(device::Port* port, bool autoReconnect)
{
    this->port = port;
    this->autoReconnect = autoReconnect;
    if (modbus.IsOpen() || !modbus.OpenProtocol(port) || !legacy.OpenProtocol(port)) return false;

    connect(&modbus, &ModbusProtocol::ReadFinished, this, &SgitemProtocol::ModbusReadFinished);
    connect(&modbus, &ModbusProtocol::WriteFinished, this, [this]() { ModbusWriteFinished(); });
    connect(&modbus, &ModbusProtocol::Connected, this, &SgitemProtocol::ModbusConnected);
    connect(&legacy, &LegacyProtocol::ReadFinished, this, &SgitemProtocol::LegacyReadFinished);
    connect(&legacy, &LegacyProtocol::WriteFinished, this, &SgitemProtocol::LegacyWriteFinished);

    _notconnected = false;
    modernConnected = false;
    legacyConnected = false;
    codec = &modernCodec;
    return true;
}

void SgitemProtocol::CloseProtocol()
{
    modbus.disconnect();
    modbus.CloseProtocol();
    legacy.disconnect();
    legacy.CloseProtocol();
    EndOperation();
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

bool SgitemProtocol::BeginOperation()
{
    bool expected = false;
    if (!busy.compare_exchange_strong(expected, true))
        return false;

    isBusy = true;
    return true;
}

void SgitemProtocol::EndOperation()
{
    isBusy = false;
    busy.store(false);
    readInProgress = false;
    readProbeIndex = -1;
    readProbeCount = 0;
}

void SgitemProtocol::StartReadModern()
{
    modbus.SetSlaveAddr(slaveAddr);
    modbus.Read(1500, SgitemDataSize / 2);
}

void SgitemProtocol::StartReadLegacy()
{
    legacy.ReadAllData(slaveAddr);
}

void SgitemProtocol::BuildReadProbeOrder()
{
    readProbeCount = 0;
    const ReadProbe modernProbe{&modernCodec, false, &SgitemProtocol::StartReadModern};
    const ReadProbe legacyProbe{&legacyCodec, true, &SgitemProtocol::StartReadLegacy};

    // Sticky probing order: prefer protocol that succeeded recently.
    // This avoids paying modern timeout on every cycle for legacy-only devices.
    const bool preferLegacy =
        legacyConnected || (codec == &legacyCodec && !modernConnected);

    auto appendProbe = [this](const ReadProbe& probe) {
        if (probe.deprecated && !legacyFallbackEnabled)
            return;
        readProbeOrder[readProbeCount++] = probe;
    };

    if (preferLegacy)
    {
        appendProbe(legacyProbe);
        appendProbe(modernProbe);
    }
    else
    {
        appendProbe(modernProbe);
        appendProbe(legacyProbe);
    }
}

bool SgitemProtocol::StartReadProbeAt(int index)
{
    if (index < 0 || index >= readProbeCount)
        return false;

    readProbeIndex = index;
    const auto& probe = readProbeOrder[readProbeIndex];
    if (probe.startRead == nullptr)
        return false;
    (this->*probe.startRead)();
    return true;
}

bool SgitemProtocol::StartNextReadProbe()
{
    return StartReadProbeAt(readProbeIndex + 1);
}

bool SgitemProtocol::IsActiveReadProbeModern() const
{
    if (!readInProgress || readProbeIndex < 0 || readProbeIndex >= readProbeCount)
        return false;
    const auto& probe = readProbeOrder[readProbeIndex];
    return probe.codec != nullptr && probe.codec->IsModern();
}

bool SgitemProtocol::IsActiveReadProbeLegacy() const
{
    if (!readInProgress || readProbeIndex < 0 || readProbeIndex >= readProbeCount)
        return false;
    const auto& probe = readProbeOrder[readProbeIndex];
    return probe.startRead == &SgitemProtocol::StartReadLegacy;
}

bool SgitemProtocol::RequiresModernForWrite()
{
    if (IsModern())
        return true;

    EmitWriteFailure();
    return false;
}

void SgitemProtocol::EmitWriteFailure()
{
    EndOperation();
    emit WriteFinished(false);
}

QByteArray SgitemProtocol::BuildLegacyPayload() const
{
    QByteArray payload(90, '\0');
    setF32LE(payload, 0, static_cast<float>(data.U));
    setF32LE(payload, 4, static_cast<float>(data.C));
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
    setF32LE(payload, 60, 0.0f);
    setI8(payload, 64, data.rT);
    setI8(payload, 65, data.dT);
    setU16LE(payload, 66, 0);
    setU16LE(payload, 68, data.Livecnt);
    setU16LE(payload, 70, data.P1cnt);
    setU16LE(payload, 72, data.P2cnt);
    setU16LE(payload, 74, data.Prcnt);
    setU16LE(payload, 76, data.tP1cnt);
    setU16LE(payload, 78, data.Snum);
    setU8(payload, 80, data.Nnum);
    setI8(payload, 81, data.T);
    setU8(payload, 82, toLegacyTypeByte(data.Type));
    // Legacy 2.0 wire layout is 90 bytes:
    // type[82], valve[83], reserved2[84..85], flags1[86], flags2[87], version[88..89].
    setU8(payload, 83, data.Valv ? 1 : 0);
    setU16LE(payload, 84, 0);
    setU8(payload, 86, data.iFlags.raw() & 0xFF);
    setU8(payload, 87, data.eFlags.raw());
    setU8(payload, 88, data.vMaj);
    setU8(payload, 89, data.vMin);
    return payload;
}

void SgitemProtocol::ModbusReadFinished()
{
    if (readInProgress && !IsActiveReadProbeModern())
        return;

    bool decoded = false;
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        decoded = modernCodec.Decode(modbus.Result(), data);
    }
    const bool noerr = (modbus.Error() == NoError) && decoded;

    if (!noerr && readInProgress && IsActiveReadProbeModern())
    {
        modernConnected = false;
        legacyConnected = false;
        if (StartNextReadProbe())
            return;
    }

    if (noerr)
    {
        modernConnected = true;
        legacyConnected = false;
        codec = &modernCodec;
    }

    EndOperation();
    emit ReadFinished(noerr);
}

void SgitemProtocol::LegacyReadFinished()
{
    if (readInProgress && !IsActiveReadProbeLegacy() && !legacyProbeInProgress)
        return;

    bool decoded = false;
    if (legacy.Error() == LegacyNoError)
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        decoded = legacyCodec.Decode(legacy.Result(), data);
    }

    if (legacyProbeInProgress)
    {
        legacyProbeInProgress = false;
        connectInProgress = false;
        modernRequested = false;

        if (decoded)
        {
            modernConnected = false;
            legacyConnected = true;
            codec = &legacyCodec;
            _notconnected = false;
        }
        else
        {
            legacyConnected = false;
            _notconnected = true;
        }

        EndOperation();
        emit Connected(decoded);
        return;
    }

    if (decoded)
    {
        modernConnected = false;
        legacyConnected = true;
        codec = &legacyCodec;
        _notconnected = false;
    }
    else if (readInProgress && IsActiveReadProbeLegacy())
    {
        if (StartNextReadProbe())
            return;
    }
    else if (!modernConnected)
    {
        legacyConnected = false;
        _notconnected = true;
    }

    EndOperation();
    emit ReadFinished(decoded);
}

void SgitemProtocol::LegacyWriteFinished(bool success)
{
    EndOperation();
    emit WriteFinished(success);
}

void SgitemProtocol::ModbusWriteFinished(bool success)
{
    EndOperation();
    emit WriteFinished(modbus.Error() == NoError && success);
}

void SgitemProtocol::ModbusConnected(bool isConnected)
{
    if (!isConnected)
    {
        if (!connectInProgress && readInProgress && IsActiveReadProbeModern())
        {
            // Read by modern timed out: immediately try next protocol in the same poll cycle.
            modernConnected = false;
            legacyConnected = false;
            if (StartNextReadProbe())
                return;
        }

        if (connectInProgress && modernRequested && legacyFallbackEnabled)
        {
            // Modern handshake failed: immediately probe legacy in the same cycle.
            modernRequested = false;
            modernConnected = false;
            legacyConnected = false;
            _notconnected = false;
            legacyProbeInProgress = true;
            legacy.ReadAllData(slaveAddr);
            return;
        }

        modernConnected = false;
        connectInProgress = false;
        _notconnected = true;
        if (!legacyConnected && autoReconnect && modernRequested)
        {
            modbus.Handshake(slaveAddr);
            return;
        }
    }
    else
    {
        connectInProgress = false;
        modernConnected = true;
        legacyConnected = false;
        codec = &modernCodec;
    }

    emit Connected(isConnected);
    EndOperation();
}

std::unique_ptr<domain::SgitemData> SgitemProtocol::Result()
{
    if (!GetState().Connected)
        return nullptr;

    std::lock_guard<std::mutex> lock(dataMutex);
    return std::make_unique<domain::SgitemData>(data);
}

void SgitemProtocol::ResetDevice()
{
    if (!BeginOperation()) return;

    modbus.WriteSingle(2000, 0x55, MB_FLAG_NOENCRYPTION | MB_FLAG_NOWAITINGRESPONSE);
    Disconnect();
    emit ModbusConnected(false);
}

void SgitemProtocol::ResetDeviceBroadcast(device::Port& port)
{
    const unsigned char data[] = { 0x00, 0x06, 0x07, 0xD0, 0x00, 0x55, 0x48, 0xA9 };
    QByteArray buff = QByteArray::fromRawData((const char*)data, sizeof(data));
    port.Send(buff);
}

void SgitemProtocol::ResetCalibration()
{
   if (!BeginOperation()) return;

   const bool useLegacy = legacyConnected && !modernConnected;
   if (!useLegacy && IsModern())
   {
       std::vector<uint16_t> buff(26);
       modbus.WriteMultiple(1540, buff);
   }
   else
   {
       codec = &legacyCodec;
       clearCalibrationFields(data);
       // Legacy 2.0 uses dedicated reset-calibration command (offset 20, len 40).
       // Writing full payload here may corrupt calibration-related fields on some devices.
       legacy.ResetCalibration(slaveAddr);
   }
}

void SgitemProtocol::ResetCounters()
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    data.P1cnt = 0;
    data.P2cnt = 0;
    data.Prcnt = 0;
    data.tP1cnt = 0;
    data.tP2cnt = 0;

    if (IsModern())
    {
        std::vector<uint16_t> buff(5);
        buff.push_back(43800);
        modbus.WriteMultiple(1534, buff);
    }
    else
    {
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
    }
}

void SgitemProtocol::ResetTempCorr()
{
    if (!BeginOperation()) return;
    if (!RequiresModernForWrite()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }
    std::vector<uint16_t> buff = {0};
    modbus.WriteMultiple(1521, buff);
}

void SgitemProtocol::SetTempCorr(int8_t temp)
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    // UI provides correction value directly; legacy 2.0 wrote this value as-is.
    data.dT = temp;
    std::vector<uint16_t> buff;
    buff.push_back(static_cast<uint16_t>(static_cast<int16_t>(data.dT)));
    if (IsModern())
        modbus.WriteMultiple(1521, buff);
    else
        legacy.WriteTempCorr(slaveAddr, static_cast<int8_t>(data.dT));
}

void SgitemProtocol::SetGasMixSettings1(numeric::fixed gasMix, uint orgID)
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    QDate date = QDate::currentDate();

    data.ID0.Type = 1;
    data.ID0.OrgID = orgID;
    data.D0.Day = date.day();
    data.D0.Month = date.month();
    data.D0.Year = date.year() - 2020;
    data.PGS0 = gasMix;
    data.uPGS0 = data.U;
    try
    {
        data.A1 = (data.PGS1 - data.PGS0)/(data.uPGS1 - data.uPGS0);
        data.B1 = data.PGS0 - (data.uPGS0 * data.A1);
    }
    catch (...)
    {
        ModbusWriteFinished(false);
        return;
    }
    if (IsModern())
        modbus.WriteMultiple(1540, data.toVector(40, 10));
    else
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
}

void SgitemProtocol::SetGasMixSettings2(numeric::fixed gasMix, uint orgID)
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    QDate date = QDate::currentDate();

    data.ID1.Type = 1;
    data.ID1.OrgID = orgID;
    data.D1.Day = date.day();
    data.D1.Month = date.month();
    data.D1.Year = date.year() - 2020;
    data.PGS1 = gasMix;
    data.uPGS1 = data.U;
    try
    {
        data.A1 = (data.PGS1 - data.PGS0)/(data.uPGS1 - data.uPGS0);
        data.B1 = data.PGS0 - (data.uPGS0 * data.A1);
        if (data.Type.SensorType == FLAG_CH4_TYPE)
        {
            data.A2 = (data.PGS2 - data.PGS1)/(data.uPGS2 - data.uPGS1);
            data.B2 = data.PGS1 - (data.uPGS1 * data.A2);
        }
    }
    catch (...)
    {
        ModbusWriteFinished(false);
        return;
    }
    if (IsModern())
    {
        if (data.Type.SensorType == FLAG_CH4_TYPE)
            modbus.WriteMultiple(1546, data.toVector(46, 14));
        else
            modbus.WriteMultiple(1546, data.toVector(46, 10));
    }
    else
    {
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
    }
}

void SgitemProtocol::SetGasMixSettings3(numeric::fixed gasMix, uint orgID)
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    QDate date = QDate::currentDate();

    data.ID2.Type = 1;
    data.ID2.OrgID = orgID;
    data.D2.Day = date.day();
    data.D2.Month = date.month();
    data.D2.Year = date.year() - 2020;
    data.PGS2 = gasMix;
    data.uPGS2 = data.U;
    try
    {
        data.A2 = (data.PGS2 - data.PGS1)/(data.uPGS2 - data.uPGS1);
        data.B2 = data.PGS1 - (data.uPGS1 * data.A2);
    }
    catch (...)
    {
        ModbusWriteFinished(false);
        return;
    }
    if (IsModern())
        modbus.WriteMultiple(1556, data.toVector(56, 10));
    else
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
}

void SgitemProtocol::SetTempComp(const domain::TempComp& tempComp)
{
    if (!BeginOperation()) return;
    if (!RequiresModernForWrite()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    data.tcC0 = tempComp.tempC1;
    data.tcC1 = tempComp.tempC2;
    data.tcC2 = tempComp.tempC3;
    data.tcC3 = tempComp.tempC4;
    data.tcT0 = tempComp.temp1;
    data.tcT1 = tempComp.temp2;
    data.tcT2 = tempComp.temp3;
    if (IsModern())
        modbus.WriteMultiple(1522, data.toVector(22, 10));
    else
        EmitWriteFailure();
}

void SgitemProtocol::SetPrimarySettings(const domain::PrimarySettings& settings)
{
    if (!BeginOperation()) return;

    if (!GetState().NoError || !GetState().Connected)
    {
        ModbusWriteFinished(false);
        return;
    }

    if (settings.flags.Thresholds)
    {
        data.P1 = settings.P1;
        data.P2 = settings.P2;
        data.Pr = settings.Pr;
    }

    if (settings.flags.TempThresholds)
    {
        data.tP1 = settings.tP1;
        data.tP2 = settings.tP2;
    }

    if (settings.flags.SensorType)
        data.Type.SensorType = settings.Type.SensorType;

    if (settings.flags.DeviceClass)
        data.Type.DeviceClass = settings.Type.DeviceClass;

    if (settings.flags.Valve)
        data.Valv = settings.Valv;

    if (settings.flags.SerialNumber)
        data.Snum = settings.Snum;

    if (settings.flags.LiveCounter)
        data.Livecnt = settings.Livecnt;

    data.Nnum = settings.Nnum;

    if (settings.flags.ResetCounters)
    {
        data.P1cnt = 0;
        data.P2cnt = 0;
        data.Prcnt = 0;
        data.tP1cnt = 0;
        data.tP2cnt = 0;
    }

    if (settings.flags.ResetTCompensation)
    {
        if (data.Type.SensorType == FLAG_CH4_TYPE)
        {
            data.tcC0 = 1;
            data.tcC1 = 0.915;
            data.tcC2 = 0.9;
            data.tcC3 = 1.075;
            data.tcT0 = 13;
            data.tcT1 = 27;
            data.tcT2 = 40;
        }
        else
        {
            data.tcC0 = 0;
            data.tcC1 = 0;
            data.tcC2 = 0;
            data.tcC3 = 0;
            data.tcT0 = 0;
            data.tcT1 = 0;
            data.tcT2 = 0;
        }
    }

    if (settings.flags.ResetTempCorr)
        data.dT = 0;

    auto buff = data.toVector();

    if (settings.flags.ResetCalibration)
    {
        std::fill(buff.begin() + 26, buff.end(), 0);
        clearCalibrationFields(data);
    }
    if (IsModern())
        modbus.WriteMultiple(1514, buff);
    else
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
}

void SgitemProtocol::Connect(uint8_t slaveAddr)
{
    if (!BeginOperation()) return;

    this->slaveAddr = slaveAddr;
    _notconnected = false;
    modernRequested = true;
    connectInProgress = true;
    legacyProbeInProgress = false;
    modbus.Handshake(slaveAddr);
}

void SgitemProtocol::SetLegacyFallbackEnabled(bool enabled)
{
    legacyFallbackEnabled = enabled;
}

void SgitemProtocol::GetData()
{
    if (!BeginOperation()) return;
    readInProgress = true;
    BuildReadProbeOrder();
    if (!StartReadProbeAt(0))
    {
        EndOperation();
        emit ReadFinished(false);
    }
}

void SgitemProtocol::SendData(const domain::SgitemData& data)
{
    if (!BeginOperation()) return;

    if (IsModern())
        modbus.WriteMultiple(1514, data.toVector());
    else
        legacy.WriteAllData(slaveAddr, BuildLegacyPayload());
}

domain::DeviceState SgitemProtocol::GetState()
{
    domain::DeviceState state;

    if (modernConnected)
        state.NoError = (modbus.Error() == NoError);
    else if (legacyConnected)
        state.NoError = (legacy.Error() == LegacyNoError);
    else if (readInProgress && IsActiveReadProbeModern())
        state.NoError = (modbus.Error() == NoError);
    else if (readInProgress && IsActiveReadProbeLegacy())
        state.NoError = (legacy.Error() == LegacyNoError);
    else
        state.NoError = false;

    state.Connected = !_notconnected && (modernConnected || legacyConnected);
    state.Busy = isBusy;
    return state;
}

int SgitemProtocol::GetGasType()
{
    return data.Type.SensorType;
}

bool SgitemProtocol::IsModern()
{
    return codec->IsModern();
}

QString SgitemProtocol::ProtocolName() const
{
    return codec->Name();
}

bool SgitemProtocol::IsDeprecatedProtocol() const
{
    return codec->IsDeprecated();
}

void SgitemProtocol::Disconnect()
{
    if (modbus.IsOpen())
    {
        _notconnected = true;
        modernConnected = false;
        legacyConnected = false;
        connectInProgress = false;
        slaveAddr = 0;
    }
}
} // namespace protocol




