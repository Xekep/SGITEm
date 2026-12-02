#include "app/presentation/controllers/primarysettingscontroller.h"

#include <QBrush>
#include <QComboBox>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>

#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/core/localenumeric.h"
#include "app/core/settings.h"
#include "app/core/utf8text.h"
#include "app/presentation/presenters/settings/settingstempcomppresenter.h"
#include "app/ui/theme.h"
#include "app/ui/windows/primarysettingsformfields.h"
#include "app/ui/windows/primarysettingstab.h"
#include "device/devicesnapshot.h"

namespace app::presentation::settings
{
using namespace app::ui::tabs::primarysettingsform;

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
}

PrimarySettingsController::PrimarySettingsController(app::core::Activate& activate,
                                                     app::ui::tabs::PrimarySettingsTab& tab)
    : activate_(activate), tab_(tab)
{
}

bool PrimarySettingsController::IsCurrent() const
{
    return tab_.IsCurrent();
}

bool PrimarySettingsController::ReadInProgress() const
{
    return tab_.ReadInProgress();
}

void PrimarySettingsController::SetReadInProgress(bool active)
{
    tab_.SetReadInProgress(active);
}

void PrimarySettingsController::ShowReadStarted(bool broadcast)
{
    tab_.SetActionFeedback(
        broadcast ? app::core::utf8::u8s(u8"Чтение широковещательных настроек...")
                  : app::core::utf8::u8s(u8"Чтение настроек датчика..."),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
}

void PrimarySettingsController::ShowReadFailure()
{
    tab_.SetActionFeedback(
        app::core::utf8::u8s(u8"Ошибка чтения"),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::ReadError);
}

void PrimarySettingsController::ShowWriteRejection()
{
    tab_.SetActionFeedback(
        app::core::utf8::u8s(u8"Проверьте заполнение полей перед записью."),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
}

std::optional<SettingsReadPresenter::Result>
PrimarySettingsController::BuildReadResult(const device::DeviceSnapshot& snapshot) const
{
    const auto& state = snapshot.state;
    if (state.Busy || !state.Connected || !state.NoError)
        return std::nullopt;

    const auto context = MakeReadContext(snapshot.isDeprecatedProtocol);
    if (snapshot.data)
        return SettingsReadPresenter::BuildFromDevice(context, *snapshot.data, snapshot.capabilities);

    return SettingsReadPresenter::BuildNoData(context);
}

void PrimarySettingsController::ApplyReadResult(const SettingsReadPresenter::Result& result)
{
    tab_.ApplyReadResult(result);
    tab_.SetActionFeedback(
        app::core::utf8::u8s(u8"Настройки успешно считаны."),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success);
    SyncUnifiedFromLegacy();
    ValidateTempCompTab();
}

PrimarySettingsController::PreparedWrite
PrimarySettingsController::PrepareWrite(bool resetRequested, int sensorResourceValue) const
{
    const auto validation = ValidateSettingsTab();
    if (!validation.settingsTableOk)
        return {validation, std::nullopt};

    return {validation, SettingsWritePresenter::Build(
        MakeWriteContext(validation.tempCompTableOk, resetRequested, sensorResourceValue))};
}

void PrimarySettingsController::SyncUnifiedFromLegacy() const
{
    tab_.SyncUnifiedFromLegacy({
        activate_.IsRegistered(),
        activate_.HasAccess(app::core::access_keys::kSerialNumber),
        activate_.HasAccess(app::core::access_keys::kThresholds),
        activate_.HasAccess(app::core::access_keys::kTempThresholds),
        activate_.HasAccess(app::core::access_keys::kTempComp),
        activate_.HasAccess(app::core::access_keys::kDeviceClass),
        activate_.HasAccess(app::core::access_keys::kSensorType)
    });
}

PrimarySettingsController::ValidationState
PrimarySettingsController::ValidateSettingsTab() const
{
    ValidationState state;
    auto* primaryTable = tab_.Table();
    if (primaryTable == nullptr)
        return state;

    QScopedValueRollback<bool> syncGuard(tab_.SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    tab_.SyncLegacyForVerification();

    const auto itemAt = [primaryTable](int row) { return primaryTable->item(row, 1); };
    auto textAt = [&](int row) -> QString {
        auto* item = itemAt(row);
        return item == nullptr ? QString() : item->text().trimmed();
    };
    auto setRowColor = [&](int row, const QColor& color) {
        auto* item = itemAt(row);
        if (item != nullptr)
            item->setBackground(QBrush(color));
    };

    const auto context = MakeValidationContext(textAt, setRowColor);

    const auto result = SettingsValidationPresenter::Evaluate(context);
    state.tempCompTableOk = result.tempCompTableOk;
    state.settingsTableOk = result.settingsTableOk;
    return state;
}

bool PrimarySettingsController::ValidateTempCompTab() const
{
    auto* primaryTable = tab_.Table();
    if (primaryTable == nullptr)
        return false;

    QScopedValueRollback<bool> syncGuard(tab_.SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    const auto itemAt = [primaryTable](int row) { return primaryTable->item(row, 1); };
    auto textAt = [&](int row) -> QString {
        auto* item = itemAt(row);
        return item == nullptr ? QString() : item->text().trimmed();
    };
    auto setRowColor = [&](int row, const QColor& color) {
        auto* item = itemAt(row);
        if (item != nullptr)
            item->setBackground(QBrush(color));
    };

    app::presentation::settings::SettingsTempCompPresenter::Context context{};
    context.rowTCompTemp1 = kPrimaryRowTCompTemp1;
    context.rowTCompTemp2 = kPrimaryRowTCompTemp2;
    context.rowTCompTemp3 = kPrimaryRowTCompTemp3;
    context.rowTCompCoeff1 = kPrimaryRowTCompCoeff1;
    context.rowTCompCoeff2 = kPrimaryRowTCompCoeff2;
    context.rowTCompCoeff3 = kPrimaryRowTCompCoeff3;
    context.rowTCompCoeff4 = kPrimaryRowTCompCoeff4;
    context.textAtRow = textAt;

    const auto result = SettingsTempCompPresenter::Evaluate(context);
    setRowColor(kPrimaryRowTCompTemp1, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompTemp2, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompTemp3, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompCoeff1, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompCoeff2, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompCoeff3, ::ui::theme::kNormal);
    setRowColor(kPrimaryRowTCompCoeff4, ::ui::theme::kNormal);
    for (const int row : result.invalidTempRows)
        setRowColor(row, ::ui::theme::kError);
    for (const int row : result.invalidCoeffRows)
        setRowColor(row, ::ui::theme::kError);
    return result.tempCompTableOk;
}

bool PrimarySettingsController::ApplySensorTypeDefaults(const app::core::Settings& settings) const
{
    const bool methaneSelected =
        sensorTypeFromCombo(tab_.SensorTypeCombo()) == UiSensorType::CH4;
    if (!methaneSelected)
    {
        tab_.SetValueAt(kPrimaryRowThreshold1, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.threshold1));
        tab_.SetValueAt(kPrimaryRowThreshold2, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.threshold2));
        tab_.SetValueAt(kPrimaryRowOverload, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.overload));
    }
    else
    {
        tab_.SetValueAt(kPrimaryRowThreshold1, app::core::localenumeric::formatDouble(settings.Gas().methane.threshold1));
        tab_.SetValueAt(kPrimaryRowThreshold2, app::core::localenumeric::formatDouble(settings.Gas().methane.threshold2));
        tab_.SetValueAt(kPrimaryRowOverload, app::core::localenumeric::formatDouble(settings.Gas().methane.overload));
        tab_.SetValueAt(kPrimaryRowTempThreshold1, QString::number(kDefaultTempThreshold1));
        tab_.SetValueAt(kPrimaryRowTempThreshold2, QString::number(kDefaultTempThreshold2));
        tab_.SetValueAt(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        tab_.SetValueAt(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        tab_.SetValueAt(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        tab_.SetValueAt(kPrimaryRowTCompCoeff1, app::core::localenumeric::formatDouble(kDefaultTCompCoeff1, 'f', 3));
        tab_.SetValueAt(kPrimaryRowTCompCoeff2, app::core::localenumeric::formatDouble(kDefaultTCompCoeff2, 'f', 3));
        tab_.SetValueAt(kPrimaryRowTCompCoeff3, app::core::localenumeric::formatDouble(kDefaultTCompCoeff3, 'f', 3));
        tab_.SetValueAt(kPrimaryRowTCompCoeff4, app::core::localenumeric::formatDouble(kDefaultTCompCoeff4, 'f', 3));
    }

    SyncUnifiedFromLegacy();
    return ValidateTempCompTab();
}

SettingsReadPresenter::Context
PrimarySettingsController::MakeReadContext(bool disableTempComp) const
{
    SettingsReadPresenter::Context context{};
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
    context.defaultTempThreshold1 = kDefaultTempThreshold1;
    context.defaultTempThreshold2 = kDefaultTempThreshold2;
    context.defaultTCompTemp1 = kDefaultTCompTemp1;
    context.defaultTCompTemp2 = kDefaultTCompTemp2;
    context.defaultTCompTemp3 = kDefaultTCompTemp3;
    context.defaultTCompCoeff1 = kDefaultTCompCoeff1;
    context.defaultTCompCoeff2 = kDefaultTCompCoeff2;
    context.defaultTCompCoeff3 = kDefaultTCompCoeff3;
    context.defaultTCompCoeff4 = kDefaultTCompCoeff4;
    context.hasValveCombo = tab_.ValveModeCombo() != nullptr;
    context.hasClassCombo = tab_.DeviceClassCombo() != nullptr;
    context.hasSensorCombo = tab_.SensorTypeCombo() != nullptr;
    context.disableTempComp = disableTempComp;
    return context;
}

SettingsWritePresenter::Context
PrimarySettingsController::MakeWriteContext(bool tempCompTableOk,
                                            bool resetRequested,
                                            int sensorResourceValue) const
{
    SettingsWritePresenter::Context context{};
    context.isRegistered = activate_.IsRegistered();
    context.hasSensorResourceAccess = activate_.HasAccess(app::core::access_keys::kSensorResource);
    context.hasSerialNumberAccess = activate_.HasAccess(app::core::access_keys::kSerialNumber);
    context.hasThresholdsAccess = activate_.HasAccess(app::core::access_keys::kThresholds);
    context.hasTempThresholdsAccess = activate_.HasAccess(app::core::access_keys::kTempThresholds);
    context.hasTempCompAccess = activate_.HasAccess(app::core::access_keys::kTempComp);
    context.hasSensorTypeAccess = activate_.HasAccess(app::core::access_keys::kSensorType);
    context.hasDeviceClassAccess = activate_.HasAccess(app::core::access_keys::kDeviceClass);
    context.canResetCalibration = activate_.HasAccess(app::core::access_keys::kCalibration) &&
                                  activate_.HasAccess(app::core::access_keys::kTempComp);
    context.resetRequested = resetRequested;
    context.methaneSelected =
        sensorTypeFromCombo(tab_.SensorTypeCombo()) == UiSensorType::CH4;
    context.tempCompTableOk = tempCompTableOk;
    context.sensorResourceValue = sensorResourceValue;
    context.valveValue = toProtocolValve(valveModeFromCombo(tab_.ValveModeCombo()));
    context.sensorTypeValue =
        toProtocolSensorType(sensorTypeFromCombo(tab_.SensorTypeCombo()));
    context.deviceClassValue =
        toProtocolDeviceClass(deviceClassFromCombo(tab_.DeviceClassCombo()));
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
    context.textAtRow = [this](int row) { return tab_.ValueAt(row); };
    return context;
}

SettingsValidationPresenter::Context
PrimarySettingsController::MakeValidationContext(
    const std::function<QString(int)>& textAtRow,
    const std::function<void(int, const QColor&)>& setRowColor) const
{
    const auto* valveCombo = tab_.ValveModeCombo();
    const auto* classCombo = tab_.DeviceClassCombo();
    const auto* sensorCombo = tab_.SensorTypeCombo();
    const bool valveOk = (valveCombo == nullptr ||
                          (valveModeFromCombo(valveCombo) == UiValveMode::WithValve ||
                           valveModeFromCombo(valveCombo) == UiValveMode::WithoutValve));
    const bool classOk = (classCombo != nullptr &&
                          (deviceClassFromCombo(classCombo) == UiDeviceClass::Domestic ||
                           deviceClassFromCombo(classCombo) == UiDeviceClass::Industrial));
    const bool sensorOk = (sensorCombo != nullptr &&
                           (sensorTypeFromCombo(sensorCombo) == UiSensorType::CH4 ||
                            sensorTypeFromCombo(sensorCombo) == UiSensorType::CO));

    SettingsValidationPresenter::Context context{};
    context.isRegistered = activate_.IsRegistered();
    context.hasSerialNumberAccess = activate_.HasAccess(app::core::access_keys::kSerialNumber);
    context.hasThresholdsAccess = activate_.HasAccess(app::core::access_keys::kThresholds);
    context.hasTempThresholdsAccess = activate_.HasAccess(app::core::access_keys::kTempThresholds);
    context.hasTempCompAccess = activate_.HasAccess(app::core::access_keys::kTempComp);
    context.hasDeviceClassAccess = activate_.HasAccess(app::core::access_keys::kDeviceClass);
    context.hasSensorTypeAccess = activate_.HasAccess(app::core::access_keys::kSensorType);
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
    context.normalColor = ::ui::theme::kNormal;
    context.errorColor = ::ui::theme::kError;
    context.textAtRow = textAtRow;
    context.setRowColor = setRowColor;
    return context;
}
} // namespace app::presentation::settings
