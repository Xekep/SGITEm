#include "app/orchestration/primarysettingsorchestrator.h"

#include <QComboBox>

#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/ui/windows/primarysettingstab.h"

namespace app::orchestration
{
namespace
{
enum class UiDeviceClass : int
{
    Domestic = 0,
    Industrial = 1
};

enum class UiSensorType : int
{
    CH4 = 0,
    CO = 1
};

enum class UiValveMode : int
{
    WithValve = 0,
    WithoutValve = 1
};

UiDeviceClass deviceClassFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiDeviceClass::Domestic;

    return static_cast<UiDeviceClass>(combo->currentData().toInt());
}

UiSensorType sensorTypeFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiSensorType::CH4;

    return static_cast<UiSensorType>(combo->currentData().toInt());
}

UiValveMode valveModeFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiValveMode::WithValve;

    return static_cast<UiValveMode>(combo->currentData().toInt());
}

uint8_t toProtocolSensorType(UiSensorType value)
{
    return value == UiSensorType::CO ? FLAG_CO_TYPE : FLAG_CH4_TYPE;
}

uint8_t toProtocolDeviceClass(UiDeviceClass value)
{
    return value == UiDeviceClass::Industrial ? FLAG_INDUSTRIAL : FLAG_DOMESTIC;
}

uint8_t toProtocolValve(UiValveMode value)
{
    return value == UiValveMode::WithValve ? 1 : 0;
}

constexpr int kPrimaryRowVersion = 0;
constexpr int kPrimaryRowAddress = 1;
constexpr int kPrimaryRowSerial = 2;
constexpr int kPrimaryRowThreshold1 = 3;
constexpr int kPrimaryRowThreshold2 = 4;
constexpr int kPrimaryRowOverload = 5;
constexpr int kPrimaryRowDeviceClass = 6;
constexpr int kPrimaryRowSensorType = 7;
constexpr int kPrimaryRowValveMode = 8;
constexpr int kPrimaryRowTempThreshold1 = 9;
constexpr int kPrimaryRowTempThreshold2 = 10;
constexpr int kPrimaryRowTCompTemp1 = 11;
constexpr int kPrimaryRowTCompTemp2 = 12;
constexpr int kPrimaryRowTCompTemp3 = 13;
constexpr int kPrimaryRowTCompCoeff1 = 14;
constexpr int kPrimaryRowTCompCoeff2 = 15;
constexpr int kPrimaryRowTCompCoeff3 = 16;
constexpr int kPrimaryRowTCompCoeff4 = 17;

constexpr int kDefaultTCompTemp1 = 13;
constexpr int kDefaultTCompTemp2 = 27;
constexpr int kDefaultTCompTemp3 = 40;
constexpr double kDefaultTCompCoeff1 = 1.0;
constexpr double kDefaultTCompCoeff2 = 0.915;
constexpr double kDefaultTCompCoeff3 = 0.9;
constexpr double kDefaultTCompCoeff4 = 1.075;
}

app::presentation::settings::SettingsReadPresenter::Context
PrimarySettingsOrchestrator::MakeReadContext(const app::ui::tabs::PrimarySettingsTab* tab,
                                             bool disableTempComp) const
{
    app::presentation::settings::SettingsReadPresenter::Context context{};
    context.rowVersion = kPrimaryRowVersion;
    context.rowAddress = kPrimaryRowAddress;
    context.rowSerial = kPrimaryRowSerial;
    context.rowThreshold1 = kPrimaryRowThreshold1;
    context.rowThreshold2 = kPrimaryRowThreshold2;
    context.rowOverload = kPrimaryRowOverload;
    context.rowTempThreshold1 = kPrimaryRowTempThreshold1;
    context.rowTempThreshold2 = kPrimaryRowTempThreshold2;
    context.rowTCompTemp1 = kPrimaryRowTCompTemp1;
    context.rowTCompTemp2 = kPrimaryRowTCompTemp2;
    context.rowTCompTemp3 = kPrimaryRowTCompTemp3;
    context.rowTCompCoeff1 = kPrimaryRowTCompCoeff1;
    context.rowTCompCoeff2 = kPrimaryRowTCompCoeff2;
    context.rowTCompCoeff3 = kPrimaryRowTCompCoeff3;
    context.rowTCompCoeff4 = kPrimaryRowTCompCoeff4;
    context.defaultTempThreshold1 = 40;
    context.defaultTempThreshold2 = 70;
    context.defaultTCompTemp1 = kDefaultTCompTemp1;
    context.defaultTCompTemp2 = kDefaultTCompTemp2;
    context.defaultTCompTemp3 = kDefaultTCompTemp3;
    context.defaultTCompCoeff1 = kDefaultTCompCoeff1;
    context.defaultTCompCoeff2 = kDefaultTCompCoeff2;
    context.defaultTCompCoeff3 = kDefaultTCompCoeff3;
    context.defaultTCompCoeff4 = kDefaultTCompCoeff4;
    context.hasValveCombo = (tab != nullptr && tab->ValveModeCombo() != nullptr);
    context.hasClassCombo = (tab != nullptr && tab->DeviceClassCombo() != nullptr);
    context.hasSensorCombo = (tab != nullptr && tab->SensorTypeCombo() != nullptr);
    context.disableTempComp = disableTempComp;
    return context;
}

app::presentation::settings::SettingsWritePresenter::Context
PrimarySettingsOrchestrator::MakeWriteContext(app::core::Activate& activate,
                                              const app::ui::tabs::PrimarySettingsTab* tab,
                                              bool tempCompTableOk,
                                              bool resetRequested,
                                              int lifeCounterValue,
                                              const std::function<QString(int)>& textAtRow) const
{
    app::presentation::settings::SettingsWritePresenter::Context context{};
    context.isRegistered = activate.IsRegistered();
    context.hasLifeCounterAccess = activate.HasAccess(app::core::access_keys::kLifeCounter);
    context.hasSerialNumberAccess = activate.HasAccess(app::core::access_keys::kSerialNumber);
    context.hasThresholdsAccess = activate.HasAccess(app::core::access_keys::kThresholds);
    context.hasTempThresholdsAccess = activate.HasAccess(app::core::access_keys::kTempThresholds);
    context.hasTempCompAccess = activate.HasAccess(app::core::access_keys::kTempComp);
    context.hasSensorTypeAccess = activate.HasAccess(app::core::access_keys::kSensorType);
    context.hasDeviceClassAccess = activate.HasAccess(app::core::access_keys::kDeviceClass);
    context.canResetCalibration = activate.HasAccess(app::core::access_keys::kCalibration) &&
                                  activate.HasAccess(app::core::access_keys::kTempComp);
    context.resetRequested = resetRequested;
    context.methaneSelected =
        sensorTypeFromCombo(tab == nullptr ? nullptr : tab->SensorTypeCombo()) == UiSensorType::CH4;
    context.tempCompTableOk = tempCompTableOk;
    context.lifeCounterValue = lifeCounterValue;
    context.valveValue = toProtocolValve(valveModeFromCombo(tab == nullptr ? nullptr : tab->ValveModeCombo()));
    context.sensorTypeValue =
        toProtocolSensorType(sensorTypeFromCombo(tab == nullptr ? nullptr : tab->SensorTypeCombo()));
    context.deviceClassValue =
        toProtocolDeviceClass(deviceClassFromCombo(tab == nullptr ? nullptr : tab->DeviceClassCombo()));
    context.rowAddress = kPrimaryRowAddress;
    context.rowSerial = kPrimaryRowSerial;
    context.rowThreshold1 = kPrimaryRowThreshold1;
    context.rowThreshold2 = kPrimaryRowThreshold2;
    context.rowOverload = kPrimaryRowOverload;
    context.rowTempThreshold1 = kPrimaryRowTempThreshold1;
    context.rowTempThreshold2 = kPrimaryRowTempThreshold2;
    context.rowTCompTemp1 = kPrimaryRowTCompTemp1;
    context.rowTCompTemp2 = kPrimaryRowTCompTemp2;
    context.rowTCompTemp3 = kPrimaryRowTCompTemp3;
    context.rowTCompCoeff1 = kPrimaryRowTCompCoeff1;
    context.rowTCompCoeff2 = kPrimaryRowTCompCoeff2;
    context.rowTCompCoeff3 = kPrimaryRowTCompCoeff3;
    context.rowTCompCoeff4 = kPrimaryRowTCompCoeff4;
    context.textAtRow = textAtRow;
    return context;
}

app::presentation::settings::SettingsValidationPresenter::Context
PrimarySettingsOrchestrator::MakeValidationContext(
    app::core::Activate& activate,
    const app::ui::tabs::PrimarySettingsTab* tab,
    const QColor& normalColor,
    const QColor& errorColor,
    const std::function<QString(int)>& textAtRow,
    const std::function<void(int, const QColor&)>& setRowColor) const
{
    const auto* valveCombo = tab == nullptr ? nullptr : tab->ValveModeCombo();
    const auto* classCombo = tab == nullptr ? nullptr : tab->DeviceClassCombo();
    const auto* sensorCombo = tab == nullptr ? nullptr : tab->SensorTypeCombo();
    const bool valveOk = (valveCombo == nullptr ||
                          (valveModeFromCombo(valveCombo) == UiValveMode::WithValve ||
                           valveModeFromCombo(valveCombo) == UiValveMode::WithoutValve));
    const bool classOk = (classCombo != nullptr &&
                          (deviceClassFromCombo(classCombo) == UiDeviceClass::Domestic ||
                           deviceClassFromCombo(classCombo) == UiDeviceClass::Industrial));
    const bool sensorOk = (sensorCombo != nullptr &&
                           (sensorTypeFromCombo(sensorCombo) == UiSensorType::CH4 ||
                            sensorTypeFromCombo(sensorCombo) == UiSensorType::CO));

    app::presentation::settings::SettingsValidationPresenter::Context context{};
    context.isRegistered = activate.IsRegistered();
    context.hasSerialNumberAccess = activate.HasAccess(app::core::access_keys::kSerialNumber);
    context.hasThresholdsAccess = activate.HasAccess(app::core::access_keys::kThresholds);
    context.hasTempThresholdsAccess = activate.HasAccess(app::core::access_keys::kTempThresholds);
    context.hasTempCompAccess = activate.HasAccess(app::core::access_keys::kTempComp);
    context.hasDeviceClassAccess = activate.HasAccess(app::core::access_keys::kDeviceClass);
    context.hasSensorTypeAccess = activate.HasAccess(app::core::access_keys::kSensorType);
    context.methaneSelected = sensorTypeFromCombo(sensorCombo) == UiSensorType::CH4;
    context.valveValid = valveOk;
    context.classValid = classOk;
    context.sensorValid = sensorOk;
    context.rowAddress = kPrimaryRowAddress;
    context.rowSerial = kPrimaryRowSerial;
    context.rowThreshold1 = kPrimaryRowThreshold1;
    context.rowThreshold2 = kPrimaryRowThreshold2;
    context.rowOverload = kPrimaryRowOverload;
    context.rowValveMode = kPrimaryRowValveMode;
    context.rowTempThreshold1 = kPrimaryRowTempThreshold1;
    context.rowTempThreshold2 = kPrimaryRowTempThreshold2;
    context.rowTCompTemp1 = kPrimaryRowTCompTemp1;
    context.rowTCompTemp2 = kPrimaryRowTCompTemp2;
    context.rowTCompTemp3 = kPrimaryRowTCompTemp3;
    context.rowTCompCoeff1 = kPrimaryRowTCompCoeff1;
    context.rowTCompCoeff2 = kPrimaryRowTCompCoeff2;
    context.rowTCompCoeff3 = kPrimaryRowTCompCoeff3;
    context.rowTCompCoeff4 = kPrimaryRowTCompCoeff4;
    context.normalColor = normalColor;
    context.errorColor = errorColor;
    context.textAtRow = textAtRow;
    context.setRowColor = setRowColor;
    return context;
}
} // namespace app::orchestration
