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
void ApplyResetCounters(protocol::model::SgitemData& data);
RegisterWriteCommand MakeResetCountersCommand();
RegisterWriteCommand MakeResetTempCorrCommand();
RegisterWriteCommand MakeSetTempCorrCommand(int8_t measuredTemp, int8_t targetTemp);
void ApplyLegacyTempCorr(protocol::model::SgitemData& data, int8_t targetTemp);
bool ApplyGasMixSettings1(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings1Command(const protocol::model::SgitemData& data);
bool ApplyGasMixSettings2(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings2Command(const protocol::model::SgitemData& data);
bool ApplyGasMixSettings3(protocol::model::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
RegisterWriteCommand MakeGasMixSettings3Command(const protocol::model::SgitemData& data);
void ApplyTempComp(protocol::model::SgitemData& data, const domain::TempComp& tempComp);
RegisterWriteCommand MakeTempCompCommand(const protocol::model::SgitemData& data);
void ApplyPrimarySettings(protocol::model::SgitemData& data, const domain::PrimarySettings& settings);
RegisterWriteCommand MakePrimarySettingsCommand(protocol::model::SgitemData& data, const domain::PrimarySettings& settings);
RegisterWriteCommand MakeFullWriteCommand(const protocol::model::SgitemData& data);
} // namespace protocol::writeplanner

#endif // SGITEMWRITEPLANNER_H
