#ifndef SGITEMWRITEPLANNER_H
#define SGITEMWRITEPLANNER_H

#include <vector>
#include <QDate>
#include "domain/sgitem.h"

namespace protocol::writeplanner
{
struct ModernWriteCommand
{
    uint16_t startRegister = 0;
    std::vector<uint16_t> values;
};

ModernWriteCommand MakeResetCalibrationCommand();
void ApplyResetCounters(domain::SgitemData& data);
ModernWriteCommand MakeResetCountersCommand();
ModernWriteCommand MakeResetTempCorrCommand();
ModernWriteCommand MakeSetTempCorrCommand(int8_t measuredTemp, int8_t targetTemp);
void ApplyLegacyTempCorr(domain::SgitemData& data, int8_t targetTemp);
bool ApplyGasMixSettings1(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
ModernWriteCommand MakeGasMixSettings1Command(const domain::SgitemData& data);
bool ApplyGasMixSettings2(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
ModernWriteCommand MakeGasMixSettings2Command(const domain::SgitemData& data);
bool ApplyGasMixSettings3(domain::SgitemData& data, numeric::fixed gasMix, uint orgID, const QDate& date);
ModernWriteCommand MakeGasMixSettings3Command(const domain::SgitemData& data);
void ApplyTempComp(domain::SgitemData& data, const domain::TempComp& tempComp);
ModernWriteCommand MakeTempCompCommand(const domain::SgitemData& data);
void ApplyPrimarySettings(domain::SgitemData& data, const domain::PrimarySettings& settings);
ModernWriteCommand MakePrimarySettingsCommand(domain::SgitemData& data, const domain::PrimarySettings& settings);
ModernWriteCommand MakeFullWriteCommand(const domain::SgitemData& data);
} // namespace protocol::writeplanner

#endif // SGITEMWRITEPLANNER_H
