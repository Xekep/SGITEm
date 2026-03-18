#ifndef SGITEMWRITEPLANNER_H
#define SGITEMWRITEPLANNER_H

#include <vector>

#include <QDate>

#include "domain/sgitem.h"
#include "protocol/model/sgitempayload.h"

namespace protocol::writeplanner
{
struct RegisterWriteCommand
{
    uint16_t startRegister = 0;
    std::vector<uint16_t> values;
};

RegisterWriteCommand MakeResetCalibrationCommand();
void ApplyResetCounters(domain::SgitemData& data);
RegisterWriteCommand MakeResetCountersCommand();
RegisterWriteCommand MakeResetTempCorrCommand();
RegisterWriteCommand MakeSetTempCorrCommand(int8_t measuredTemp, int8_t targetTemp);
void ApplyLegacyTempCorr(domain::SgitemData& data, int8_t targetTemp);
bool ApplyGasMixSettings1(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings1Command(const domain::SgitemData& data);
bool ApplyGasMixSettings2(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings2Command(const domain::SgitemData& data);
bool ApplyGasMixSettings3(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings3Command(const domain::SgitemData& data);
void ApplyTempComp(domain::SgitemData& data, const domain::TempComp& tempComp);
RegisterWriteCommand MakeTempCompCommand(const domain::SgitemData& data);
void ApplyPrimarySettings(domain::SgitemData& data, const domain::PrimarySettings& settings);
RegisterWriteCommand MakePrimarySettingsCommand(domain::SgitemData& data, const domain::PrimarySettings& settings);
RegisterWriteCommand MakeFullWriteCommand(const domain::SgitemData& data);
} // namespace protocol::writeplanner

#endif // SGITEMWRITEPLANNER_H
