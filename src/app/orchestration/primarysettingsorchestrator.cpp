#include "app/orchestration/primarysettingsorchestrator.h"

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
#include "app/features/pollingstatusfeature.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/ui/theme.h"
#include "app/ui/windows/primarysettingstab.h"
#include "workflow/workflowcontroller.h"
#include "app/core/utf8text.h"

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

void PrimarySettingsOrchestrator::InitializeTabLayout(app::ui::tabs::PrimarySettingsTab* tab,
                                                      QObject* eventFilterTarget,
                                                      const app::ui::tabs::PrimarySettingsTab::Callbacks& callbacks) const
{
    if (tab == nullptr)
        return;

    tab->SetupLayout(eventFilterTarget, callbacks);
}

void PrimarySettingsOrchestrator::SyncUnifiedFromLegacy(app::core::Activate& activate,
                                                        app::ui::tabs::PrimarySettingsTab* tab) const
{
    if (tab == nullptr)
        return;

    tab->SyncUnifiedFromLegacy({
        activate.IsRegistered(),
        activate.HasAccess(app::core::access_keys::kSerialNumber),
        activate.HasAccess(app::core::access_keys::kThresholds),
        activate.HasAccess(app::core::access_keys::kTempThresholds),
        activate.HasAccess(app::core::access_keys::kTempComp),
        activate.HasAccess(app::core::access_keys::kDeviceClass),
        activate.HasAccess(app::core::access_keys::kSensorType)
    });
}

void PrimarySettingsOrchestrator::SyncLegacyFromUnified(app::ui::tabs::PrimarySettingsTab* tab, int row) const
{
    if (tab != nullptr)
        tab->SyncLegacyFromUnified(row);
}

void PrimarySettingsOrchestrator::SyncLegacyForVerification(app::ui::tabs::PrimarySettingsTab* tab) const
{
    if (tab != nullptr)
        tab->SyncLegacyForVerification();
}

void PrimarySettingsOrchestrator::UpdateReadOverlayGeometry(app::ui::tabs::PrimarySettingsTab* tab) const
{
    if (tab != nullptr)
        tab->UpdateReadOverlayGeometry();
}

void PrimarySettingsOrchestrator::UpdateReadOverlayText(app::ui::tabs::PrimarySettingsTab* tab) const
{
    if (tab != nullptr)
        tab->UpdateReadOverlayText();
}

void PrimarySettingsOrchestrator::SetReadInProgress(app::ui::tabs::PrimarySettingsTab* tab, bool active) const
{
    if (tab != nullptr)
        tab->SetReadInProgress(active);
}

PrimarySettingsOrchestrator::ValidationState
PrimarySettingsOrchestrator::ValidateSettingsTab(app::core::Activate& activate,
                                                 app::ui::tabs::PrimarySettingsTab* tab) const
{
    ValidationState state;
    auto* primaryTable = tab == nullptr ? nullptr : tab->Table();
    if (primaryTable == nullptr)
        return state;

    QScopedValueRollback<bool> syncGuard(tab->SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    SyncLegacyForVerification(tab);

    auto itemAt = [tab](int row) -> QTableWidgetItem* {
        auto* table = tab == nullptr ? nullptr : tab->Table();
        return table == nullptr ? nullptr : table->item(row, 1);
    };
    auto textAt = [&](int row) -> QString {
        auto* item = itemAt(row);
        return item == nullptr ? QString() : item->text().trimmed();
    };
    auto setRowColor = [&](int row, const QColor& color) {
        auto* item = itemAt(row);
        if (item != nullptr)
            item->setBackground(QBrush(color));
    };

    const auto context = MakeValidationContext(
        activate,
        tab,
        ::ui::theme::kNormal,
        ::ui::theme::kError,
        textAt,
        setRowColor);

    const auto result = feature_.Validate(context);
    state.tempCompTableOk = result.tempCompTableOk;
    state.settingsTableOk = result.settingsTableOk;
    return state;
}

bool PrimarySettingsOrchestrator::ValidateTempCompTab(app::ui::tabs::PrimarySettingsTab* tab) const
{
    auto* primaryTable = tab == nullptr ? nullptr : tab->Table();
    if (primaryTable == nullptr)
        return false;

    QScopedValueRollback<bool> syncGuard(tab->SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    auto itemAt = [tab](int row) -> QTableWidgetItem* {
        return tab->Table()->item(row, 1);
    };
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

    const auto result = feature_.ValidateTempComp(context);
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

void PrimarySettingsOrchestrator::FinalizeRead(app::core::Activate& activate,
                                               app::ui::tabs::PrimarySettingsTab* tab,
                                               const std::function<void()>& refreshWriteAvailability) const
{
    app::presentation::settings::PrimarySettingsCoordinator::FinalizeReadContext context;
    context.syncUnifiedFromLegacy = [this, &activate, tab]() { SyncUnifiedFromLegacy(activate, tab); };
    context.verifyTempComp = [this, tab]() { ValidateTempCompTab(tab); };
    context.refreshWriteAvailability = refreshWriteAvailability;
    coordinator_.FinalizeRead(context);
}

void PrimarySettingsOrchestrator::ApplySensorTypeDefaults(
    app::core::Activate& activate,
    const app::core::Settings& settings,
    app::ui::tabs::PrimarySettingsTab* tab,
    bool* tempCompTableValid,
    const std::function<void()>& refreshSettingsState) const
{
    if (tab == nullptr)
        return;

    const bool methaneSelected =
        sensorTypeFromCombo(tab->SensorTypeCombo()) == UiSensorType::CH4;
    if (!methaneSelected)
    {
        tab->SetValueAt(kPrimaryRowThreshold1, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.threshold1));
        tab->SetValueAt(kPrimaryRowThreshold2, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.threshold2));
        tab->SetValueAt(kPrimaryRowOverload, app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.overload));
    }
    else
    {
        tab->SetValueAt(kPrimaryRowThreshold1, app::core::localenumeric::formatDouble(settings.Gas().methane.threshold1));
        tab->SetValueAt(kPrimaryRowThreshold2, app::core::localenumeric::formatDouble(settings.Gas().methane.threshold2));
        tab->SetValueAt(kPrimaryRowOverload, app::core::localenumeric::formatDouble(settings.Gas().methane.overload));
        tab->SetValueAt(kPrimaryRowTempThreshold1, QString::number(40));
        tab->SetValueAt(kPrimaryRowTempThreshold2, QString::number(70));
        tab->SetValueAt(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        tab->SetValueAt(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        tab->SetValueAt(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        tab->SetValueAt(kPrimaryRowTCompCoeff1, app::core::localenumeric::formatDouble(kDefaultTCompCoeff1, 'f', 3));
        tab->SetValueAt(kPrimaryRowTCompCoeff2, app::core::localenumeric::formatDouble(kDefaultTCompCoeff2, 'f', 3));
        tab->SetValueAt(kPrimaryRowTCompCoeff3, app::core::localenumeric::formatDouble(kDefaultTCompCoeff3, 'f', 3));
        tab->SetValueAt(kPrimaryRowTCompCoeff4, app::core::localenumeric::formatDouble(kDefaultTCompCoeff4, 'f', 3));
    }

    SyncUnifiedFromLegacy(activate, tab);
    const bool tempCompOk = ValidateTempCompTab(tab);
    if (tempCompTableValid != nullptr)
        *tempCompTableValid = tempCompOk;
    if (refreshSettingsState)
        refreshSettingsState();
}

void PrimarySettingsOrchestrator::StartRead(const StartReadArgs& args)
{
    auto* activate = args.activate;
    auto* tab = args.tab;
    auto* pollingStatusFeature = args.pollingStatusFeature;
    auto* statusBarCoordinator = args.statusBarCoordinator;
    const auto refreshWriteAvailability = args.refreshWriteAvailability;
    const auto releaseExclusiveWriteWindow = args.releaseExclusiveWriteWindow;
    const auto emitVerifyData = args.emitVerifyData;

    if (tab != nullptr)
    {
        tab->SetActionFeedback(
            args.targetAddress == 0
                ? app::core::utf8::u8s(u8"Чтение широковещательных настроек...")
                : app::core::utf8::u8s(u8"Чтение настроек датчика..."),
            app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
    }

    const auto makeControlContext = [this, tab, releaseExclusiveWriteWindow]() {
        app::features::primarysettings::PrimarySettingsReadFlowFeature::ControlContext context;
        context.setReadInProgress = [this, tab](bool active) { SetReadInProgress(tab, active); };
        context.releaseExclusiveWriteWindow = releaseExclusiveWriteWindow;
        return context;
    };

    readFlow_.Start({
        args.owner,
        args.settingsTabIndex,
        args.sessionIndex,
        args.sessionCount,
        args.targetAddress,
        args.maxAttempts,
        args.retryDelayMs,
        args.currentTabIndex,
        args.ensureExclusiveWriteWindow,
        args.sessionAt,
        [pollingStatusFeature]() {
            if (pollingStatusFeature != nullptr)
                pollingStatusFeature->PulseTx();
        },
        [emitVerifyData]() {
            if (emitVerifyData)
                emitVerifyData(false);
        },
        [tab, statusBarCoordinator](int) {
            if (tab != nullptr)
            {
                tab->SetActionFeedback(
                    app::core::utf8::u8s(u8"Выберите сетевой адрес датчика."),
                    app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
            }
            if (statusBarCoordinator != nullptr)
            {
                statusBarCoordinator->SetQuery(
                    QString(app::core::utf8::u8s(u8"<span style=\"color:#b26a00; font-weight:600;\">Выберите сетевой адрес датчика</span>")));
            }
        },
        [tab, statusBarCoordinator](int addr) {
            if (tab != nullptr)
            {
                tab->SetActionFeedback(
                    app::core::utf8::u8s(u8"Нет ответа на чтение настроек."),
                    app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
            }
            if (statusBarCoordinator != nullptr)
            {
                statusBarCoordinator->SetQuery(
                    QString(app::core::utf8::u8s(u8"<span style=\"color:#b42318; font-weight:600;\">Запрос к датчику %1: обрыв</span>"))
                        .arg(addr));
            }
        },
        [this,
         activate,
         tab,
         pollingStatusFeature,
         refreshWriteAvailability,
         releaseExclusiveWriteWindow](const device::DeviceSnapshot& snapshot) {
            app::presentation::settings::PrimarySettingsCoordinator::ReadContext context;
            context.feature = &feature_;
            context.snapshot = snapshot;
            context.makeReadContext = [this, tab](bool isDeprecated) {
                return MakeReadContext(tab, isDeprecated);
            };
            context.onReadResult = [tab, pollingStatusFeature](
                                       const app::features::primarysettings::PrimarySettingsFeature::ReadResult& result) {
                if (pollingStatusFeature != nullptr)
                    pollingStatusFeature->SetResponseOk();
                if (tab != nullptr)
                {
                    tab->ApplyReadResult(result);
                    tab->SetActionFeedback(
                        app::core::utf8::u8s(u8"Настройки успешно считаны."),
                        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success);
                }
            };
            context.onFinalizeRead = [this, activate, tab, refreshWriteAvailability, releaseExclusiveWriteWindow]() {
                if (activate != nullptr)
                    FinalizeRead(*activate, tab, refreshWriteAvailability);
                readFlow_.Finish({
                    [this, tab](bool active) { SetReadInProgress(tab, active); },
                    releaseExclusiveWriteWindow
                });
            };
            return coordinator_.HandleRead(context);
        },
        makeControlContext()
    });
}

void PrimarySettingsOrchestrator::CancelRead(
    app::ui::tabs::PrimarySettingsTab* tab,
    const std::function<void()>& releaseExclusiveWriteWindow)
{
    readFlow_.Cancel({
        [this, tab](bool active) { SetReadInProgress(tab, active); },
        releaseExclusiveWriteWindow
    });
}

bool PrimarySettingsOrchestrator::StartWrite(const StartWriteArgs& args)
{
    if (args.activate == nullptr || args.tab == nullptr)
        return false;

    app::presentation::settings::PrimarySettingsCoordinator::WriteContext context;
    context.feature = &feature_;
    context.verifySettings = [this, &args]() {
        const auto state = ValidateSettingsTab(*args.activate, args.tab);
        if (args.tempCompTableValid != nullptr)
            *args.tempCompTableValid = state.tempCompTableOk;
        if (args.settingsTableValid != nullptr)
            *args.settingsTableValid = state.settingsTableOk;
        return args.settingsTableValid != nullptr && *args.settingsTableValid;
    };
    context.textAtRow = [tab = args.tab](int row) { return tab->ValueAt(row); };
    context.makeWriteContext = [this, &args](const std::function<QString(int)>& textAtRow) {
        return MakeWriteContext(
            *args.activate,
            args.tab,
            args.tempCompTableValid != nullptr ? *args.tempCompTableValid : true,
            args.resetRequested,
            args.lifeCounterValue,
            textAtRow);
    };
    context.onWriteResult = [&args](const app::features::primarysettings::PrimarySettingsFeature::WriteResult& result) {
        if (args.pendingPrimarySettings != nullptr)
            *args.pendingPrimarySettings = result.primarySettings;
        if (args.pendingTempCompSettings != nullptr)
            *args.pendingTempCompSettings = result.tempComp;
        if (args.shouldWriteTempCompAfterPrimary != nullptr)
            *args.shouldWriteTempCompAfterPrimary = result.writeTempCompAfterPrimary;
    };
    context.onVerifyData = args.emitVerifyData;
    context.enqueueWriteSettings = args.enqueueWriteSettings;

    if (coordinator_.HandleWrite(context))
        return true;

    args.tab->SetActionFeedback(
        app::core::utf8::u8s(u8"Проверьте заполнение полей перед записью."),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
    return false;
}

void PrimarySettingsOrchestrator::TickPresenter(const TickPresenterArgs& args)
{
    if (args.session == nullptr ||
        args.workflow == nullptr ||
        args.pendingPrimarySettings == nullptr ||
        args.pendingTempCompSettings == nullptr ||
        args.shouldWriteTempCompAfterPrimary == nullptr)
    {
        return;
    }

    app::presentation::settings::SettingsPresenter::Context context{
        *args.session,
        *args.workflow,
        *args.pendingPrimarySettings,
        *args.pendingTempCompSettings,
        *args.shouldWriteTempCompAfterPrimary,
        args.targetSessionIndex,
        args.targetAddress,
        args.emitVerifyData,
        [pollingStatusFeature = args.pollingStatusFeature]() {
            if (pollingStatusFeature != nullptr)
                pollingStatusFeature->SetResponseOk();
        },
        [pollingStatusFeature = args.pollingStatusFeature]() {
            if (pollingStatusFeature != nullptr)
                pollingStatusFeature->SetResponseNoReply();
        },
        [pollingStatusFeature = args.pollingStatusFeature]() {
            if (pollingStatusFeature != nullptr)
                pollingStatusFeature->SetResponseNA();
        },
        [pollingStatusFeature = args.pollingStatusFeature]() {
            if (pollingStatusFeature != nullptr)
                pollingStatusFeature->PulseTx();
        },
        {},
        [](int) {},
        [statusBarCoordinator = args.statusBarCoordinator](const QString& text) {
            if (statusBarCoordinator != nullptr)
                statusBarCoordinator->SetQuery(text);
        }
    };
    settingsPresenter_.Tick(context);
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
