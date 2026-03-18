#include "protocol/sgitemwriteplanner.h"

#include <algorithm>
#include "protocol/legacy/legacywritehelpers.h"

namespace protocol::writeplanner
{
RegisterWriteCommand MakeResetCalibrationCommand()
{
    RegisterWriteCommand command;
    command.startRegister = 1540;
    command.values = std::vector<uint16_t>(26);
    return command;
}

void ApplyResetCounters(protocol::model::SgitemData& data)
{
    data.P1cnt = 0;
    data.P2cnt = 0;
    data.Prcnt = 0;
    data.tP1cnt = 0;
    data.tP2cnt = 0;
}

RegisterWriteCommand MakeResetCountersCommand()
{
    RegisterWriteCommand command;
    command.startRegister = 1534;
    command.values = std::vector<uint16_t>(5, 0);
    command.values.push_back(43800);
    return command;
}

RegisterWriteCommand MakeResetTempCorrCommand()
{
    RegisterWriteCommand command;
    command.startRegister = 1521;
    command.values = {0};
    return command;
}

RegisterWriteCommand MakeSetTempCorrCommand(int8_t measuredTemp, int8_t targetTemp)
{
    const int delta = static_cast<int>(targetTemp) - static_cast<int>(measuredTemp);
    const int16_t boundedDelta = static_cast<int16_t>(std::clamp(delta, -128, 127));

    RegisterWriteCommand command;
    command.startRegister = 1521;
    command.values = {static_cast<uint16_t>(boundedDelta)};
    return command;
}

void ApplyLegacyTempCorr(protocol::model::SgitemData& data, int8_t targetTemp)
{
    data.dT = targetTemp;
}

bool ApplyGasMixSettings1(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date)
{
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
        return false;
    }
    return true;
}

RegisterWriteCommand MakeGasMixSettings1Command(const protocol::model::SgitemData& data)
{
    RegisterWriteCommand command;
    command.startRegister = 1540;
    command.values = data.toVector(40, 10);
    return command;
}

bool ApplyGasMixSettings2(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date)
{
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
        return false;
    }
    return true;
}

RegisterWriteCommand MakeGasMixSettings2Command(const protocol::model::SgitemData& data)
{
    RegisterWriteCommand command;
    command.startRegister = 1546;
    command.values = (data.Type.SensorType == FLAG_CH4_TYPE)
        ? data.toVector(46, 14)
        : data.toVector(46, 10);
    return command;
}

bool ApplyGasMixSettings3(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date)
{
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
        return false;
    }
    return true;
}

RegisterWriteCommand MakeGasMixSettings3Command(const protocol::model::SgitemData& data)
{
    RegisterWriteCommand command;
    command.startRegister = 1556;
    command.values = data.toVector(56, 10);
    return command;
}

void ApplyTempComp(protocol::model::SgitemData& data, const domain::TempComp& tempComp)
{
    data.tcC0 = tempComp.tempC1;
    data.tcC1 = tempComp.tempC2;
    data.tcC2 = tempComp.tempC3;
    data.tcC3 = tempComp.tempC4;
    data.tcT0 = tempComp.temp1;
    data.tcT1 = tempComp.temp2;
    data.tcT2 = tempComp.temp3;
}

RegisterWriteCommand MakeTempCompCommand(const protocol::model::SgitemData& data)
{
    RegisterWriteCommand command;
    command.startRegister = 1522;
    command.values = data.toVector(22, 10);
    return command;
}

void ApplyPrimarySettings(protocol::model::SgitemData& data, const domain::PrimarySettings& settings)
{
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
        ApplyResetCounters(data);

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
}

RegisterWriteCommand MakePrimarySettingsCommand(protocol::model::SgitemData& data, const domain::PrimarySettings& settings)
{
    RegisterWriteCommand command;
    command.startRegister = 1514;
    command.values = data.toVector();

    if (settings.flags.ResetCalibration)
    {
        std::fill(command.values.begin() + 26, command.values.end(), 0);
        legacywritehelpers::ClearCalibrationFields(data);
    }

    return command;
}

RegisterWriteCommand MakeFullWriteCommand(const protocol::model::SgitemData& data)
{
    RegisterWriteCommand command;
    command.startRegister = 1514;
    command.values = data.toVector();
    return command;
}
} // namespace protocol::writeplanner
