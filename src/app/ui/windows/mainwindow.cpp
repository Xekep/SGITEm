#include "app/ui/windows/mainwindow.h"
#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/core/settings.h"
#include "app/orchestration/pollingresponseorchestrator.h"
#include "app/orchestration/pollingtableorchestrator.h"
#include "app/ui/theme.h"
#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"
#include "app/ui/trend/trendwindow.h"
#include "app/ui/windows/calibrationtab.h"
#include "app/ui/windows/primarysettingstab.h"
#include "app/ui/windows/workmodetab.h"
#include "ui_mainwindow.h"
#include "build_version.h"
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QGroupBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QScopedValueRollback>
#include <QScreen>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>

namespace app::ui{
namespace
{
QString trMain(const char* sourceText)
{
    return QCoreApplication::translate("MainWindow", sourceText);
}

struct SystemInfoActionContext
{
    std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
    std::function<void(int, const QString&, bool)> emitDataSent;
    std::function<bool(const QString&)> hasAccess;
    std::function<std::unique_ptr<protocol::model::SgitemData>(int)> resultAt;
    std::function<void(app::workflow::Mode, uint32_t)> enqueueLoading;
    QWidget* fallbackParent = nullptr;
};

void handleSystemInfoContextAction(const SystemInfoActionContext& context,
                                   int requestedAbsoluteAddr,
                                   app::ui::systeminfo::SystemInfoWindow::ContextAction action,
                                   QWidget* dialogParent)
{
    const auto row = context.activePollingRowForAbsoluteAddr == nullptr
        ? std::optional<int>()
        : context.activePollingRowForAbsoluteAddr(requestedAbsoluteAddr);
    if (!row.has_value())
    {
        if (context.emitDataSent)
        {
            context.emitDataSent(
                0,
                trMain("Окно системной информации открыто для датчика вне текущего диапазона опроса"),
                false);
        }
        return;
    }

    const int index = *row;
    QWidget* parentWindow = dialogParent != nullptr ? dialogParent : context.fallbackParent;
    const auto askConfirm = [parentWindow](const QString& text) {
        return QMessageBox::question(parentWindow, nullptr, text, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok;
    };

    auto currentData = context.resultAt == nullptr ? nullptr : context.resultAt(index);
    const uint serial = currentData != nullptr ? currentData->Snum : 0;
    const QString deviceLabel = serial != 0
        ? QString(trMain("прибора № %1 (SN %2)")).arg(requestedAbsoluteAddr).arg(serial)
        : QString(trMain("прибора № %1")).arg(requestedAbsoluteAddr);

    if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCalibration)
    {
        if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kCalibration))
            return;
        if (!askConfirm(trMain("Сбросить градуировку ") + deviceLabel + "?"))
            return;
        if (context.enqueueLoading)
            context.enqueueLoading(app::workflow::Mode::ResetCalibration, static_cast<uint32_t>(index));
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCounters)
    {
        if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm(trMain("Сбросить счетчики ") + deviceLabel + "?"))
            return;
        if (context.enqueueLoading)
            context.enqueueLoading(app::workflow::Mode::ResetCounters, static_cast<uint32_t>(index));
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetLifetime)
    {
        if (context.hasAccess != nullptr && !context.hasAccess(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm(trMain("Сбросить время жизни ") + deviceLabel + "?"))
            return;
        if (context.enqueueLoading)
            context.enqueueLoading(app::workflow::Mode::ResetTempData, static_cast<uint32_t>(index));
    }
}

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

QString toLabel(UiDeviceClass value)
{
    return value == UiDeviceClass::Industrial ? trMain("Промышленный") : trMain("Бытовой");
}

QString toLabel(UiSensorType value)
{
    return value == UiSensorType::CO ? "CO" : "CH4";
}

QString toLabel(UiValveMode value)
{
    return value == UiValveMode::WithoutValve ? trMain("Без клапана") : trMain("С клапаном");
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

constexpr int kWorkDeviceCount = 32;
constexpr int kCalibrationDeviceCount = 32;
constexpr int kDedicatedDeviceSessionIndex = kWorkDeviceCount;
constexpr int kDeviceSessionCount = kDedicatedDeviceSessionIndex + 1;
constexpr int kSettingsTimerIntervalMs = 15;
constexpr int kPollDriverTickMs = 15;
constexpr int kAutoReconnectIntervalTicks = 67;
constexpr const char* kMainWindowSettingsFile = "settings.ini";
constexpr const char* kMainWindowSettingsGroup = "MAIN";
constexpr const char* kMainWindowHeightKey = "MainWindowHeight";
constexpr const char* kMainWindowPosKey = "MainWindowPos";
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
constexpr int kPrimaryRowCount = 18;
constexpr int kDefaultTCompTemp1 = 13;
constexpr int kDefaultTCompTemp2 = 27;
constexpr int kDefaultTCompTemp3 = 40;
constexpr double kDefaultTCompCoeff1 = 1.0;
constexpr double kDefaultTCompCoeff2 = 0.915;
constexpr double kDefaultTCompCoeff3 = 0.9;
constexpr double kDefaultTCompCoeff4 = 1.075;
constexpr int kResetDeviceTimeoutTicks = 200;
constexpr int kResetCalibrationDrainTicks = 80;
constexpr int kBroadcastResetPollHoldMs = 1000;
constexpr int kSignalColumnWork = 7;
constexpr int kSignalColumnCalibration = 6;
constexpr int kSignalColumnWidthPx = 69;
constexpr int kStatusIoBlinkIntervalMs = 110;
constexpr int kStatusIoActivityWindowMs = 420;
constexpr int kStatusIndicatorLedSizePx = 10;
constexpr int kStatusIndicatorWidthPx = 14;
constexpr int kStatusIndicatorOffGray = 78;
constexpr int kPrimarySpinButtonWidthPx = 24;
constexpr qint64 kSignalTooltipRefreshIntervalMs = 350;
constexpr qint64 kPollingTabEntryIdleWaitMs = 0;
constexpr qint64 kSettingsToPollingIdleWaitMs = 200;
} // namespace

MainWindow::MainWindow(app::core::Activate& activate, QWidget *parent) :
    QMainWindow(parent),
    ui_(new Ui::MainWindow),
    activate_(activate)
{
    ui_->setupUi(this);
    primarySettingsTab_ = std::make_unique<app::ui::tabs::PrimarySettingsTab>(ui_);
    calibrationTab_ = std::make_unique<app::ui::tabs::CalibrationTab>(ui_);
    workModeTab_ = std::make_unique<app::ui::tabs::WorkModeTab>(ui_);
    pollingResponseOrchestrator_ = std::make_unique<app::orchestration::PollingResponseOrchestrator>(
        pollingOrchestrator_.ViewPresenter(),
        pollingOrchestrator_.Tabs(),
        pollingOrchestrator_.Visuals(),
        pollingOrchestrator_.Signals(),
        pollingOrchestrator_.Status());
    pollingTableOrchestrator_ = std::make_unique<app::orchestration::PollingTableOrchestrator>();
    lastTabIndex_ = ui_->tabWidget->currentIndex();
    windowchrome::applyNoMaximizeButtons(this, true);

    deviceSessionManager_.Initialize(kDeviceSessionCount);
    pollingOrchestrator_.Initialize(kWorkDeviceCount);

    pollTimer_ = new QTimer(this);
    pollTimer_->start(kPollDriverTickMs);

    mainWindowBootstrapFeature_.InitializeTables({
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        ui_->methaneTableWidget,
        ui_->carbonMonoxideTableWidget,
        &pollingOrchestrator_.Signals(),
        kWorkDeviceCount,
        kCalibrationDeviceCount,
        kSignalColumnWork,
        kSignalColumnCalibration,
        kSignalColumnWidthPx,
        trMain("Связь"),
        QStringList()
            << trMain("Тип")
            << trMain("Заводской N")
            << trMain("Напряжение")
            << trMain("Концентрация")
            << trMain("Темп.")
            << trMain("Пороги")
            << trMain("Связь"),
        [this]() { applyTableTypography(); }
    });

    connect(pollTimer_, SIGNAL(timeout()), SLOT(timerOverflow()));

    connect(ui_->actionAbout, SIGNAL(triggered()), SLOT(openAboutWindow()));
    connect(ui_->actionResetDevices, SIGNAL(triggered()), SLOT(resetAllDevices()));
    connect(ui_->actionSettings, SIGNAL(triggered()), SLOT(openSettingsWindow()));
    connect(ui_->actionStart, SIGNAL(triggered()), SLOT(togglePortConnection()));
    connect(ui_->actionLicenseKey, SIGNAL(triggered()), SLOT(openActivationWindow()));
    connect(ui_->carbonMonoxideTableWidget,
            &QTableWidget::itemChanged,
            this,
            [this](QTableWidgetItem*) { verifyCalibrationTables(); });
    connect(ui_->methaneTableWidget,
            &QTableWidget::itemChanged,
            this,
            [this](QTableWidgetItem*) { verifyCalibrationTables(); });
    connect(ui_->defaultLifeButton, SIGNAL(clicked()), SLOT(applyDefaultLifeCounter()));
    connect(ui_->setGasMix1RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    connect(ui_->setGasMix2RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    connect(ui_->setGasMix3RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    connect(ui_->readSettingsButton, SIGNAL(clicked()), SLOT(startPrimarySettingsRead()));
    connect(ui_->writeSettingsButton, SIGNAL(clicked()), SLOT(startWriteOperation()));
    connect(ui_->tabWidget, SIGNAL(currentChanged(int)), SLOT(tabChanged(int)));
    connect(ui_->tempCorrButton, SIGNAL(clicked()), SLOT(startTemperatureCorrection()));

    connect(ui_->calibrateSelectedButton,  SIGNAL(clicked()), SLOT(startCalibration()));

    const QString pollHeaderHint =
        trMain("Клик: включить/исключить строку из опроса. Протяжка ЛКМ: исключить диапазон. Протяжка ПКМ: включить диапазон.");
    auto bindPollingTableSignals = [this, &pollHeaderHint](QTableWidget* table, const char* contextMenuSlot) {
        table->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(table, SIGNAL(customContextMenuRequested(QPoint)), this, contextMenuSlot);
        connect(table->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollingRowInclusion(int)));
        table->verticalHeader()->viewport()->installEventFilter(this);
        table->verticalHeader()->setToolTip(pollHeaderHint);
        connect(table, SIGNAL(cellDoubleClicked(int,int)), SLOT(openTrendWindowForPollingRow(int,int)));
        connect(table->horizontalHeader(),
                &QHeaderView::sectionDoubleClicked,
                this,
                [this](int) { toggleHideExcludedRowsInTables(); });
    };
    bindPollingTableSignals(ui_->workModeTableWidget, SLOT(showWorkTableContextMenu(QPoint)));
    bindPollingTableSignals(ui_->calibrationTableWidget, SLOT(showCalibrationTableContextMenu(QPoint)));

    const QString hideExcludedHint =
        trMain("Двойной клик по заголовку: скрыть/показать неопросные строки.");
    ui_->workModeTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);
    ui_->calibrationTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);

    settingsTabPage_ = ui_->tabWidget->widget(0);
    workModeTabPage_ = ui_->tabWidget->widget(1);
    calibrationTabPage_ = ui_->tabWidget->widget(2);

    activate_.ActivateKeyFile();
    applyRegisteredUiState();

    initializeWindowUi();

    {
        QSettings settings(QString::fromLatin1(kMainWindowSettingsFile), QSettings::IniFormat);
        settings.beginGroup(QString::fromLatin1(kMainWindowSettingsGroup));
        const int savedHeight = settings.value(QString::fromLatin1(kMainWindowHeightKey), height()).toInt();
        const QPoint savedPos = settings.value(QString::fromLatin1(kMainWindowPosKey), pos()).toPoint();
        settings.endGroup();
        resize(width(), std::max(minimumHeight(), savedHeight));

        const auto screens = QGuiApplication::screens();
        const bool posVisibleOnAnyScreen = std::any_of(
            screens.cbegin(),
            screens.cend(),
            [&savedPos](const QScreen* screen) {
                return screen != nullptr && screen->availableGeometry().contains(savedPos);
            });
        if (posVisibleOnAnyScreen)
            move(savedPos);
    }

    loadAppSettings();
    applySignalStatsSettings();
    initializeHotkeys();
    ui_->calibrateSelectedButton->setText(trMain("Градуировать"));
    ui_->calibrateSelectedButton->setToolTip(trMain("Градуировать датчики текущим ПГС"));
    ui_->calibrateSelectedButton->setStyleSheet(QString());
    ui_->calibrateSelectedButton->setProperty("gas_enabled", false);
    ui_->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui_->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // By default all active rows are included in polling.
    connect(ui_->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() { updateCalibrateSelectedActionState(); });
    applyPolledDeviceCountToTables();
    syncExcludedRowInteractivity();
    updateCalibrateSelectedActionState();
    connect(this,
            &MainWindow::dataSent,
            this,
            [this](int, const QString& text, bool success) { showActionResultToast(text, success); });

    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->EnsureDefaultSensorSelection();
    applySensorTypeDefaults();
    validateTempCompTab();
}


void MainWindow::applyRegisteredUiState()
{
    activationUiFeature_.ApplyRegisteredUi({
        activate_,
        ui_->tabWidget,
        Tabs::workModeTab,
        Tabs::settingsTab,
        Tabs::calibrationTab,
        workModeTabPage_,
        settingsTabPage_,
        calibrationTabPage_,
        ui_->lifeCounterSpinBox,
        ui_->lifeCounterLabel,
        ui_->defaultLifeButton,
        ui_->resetCheckBox,
        []() -> QWidget* { return new QWidget(); },
        [this]() {
            if (primarySettingsTab_ != nullptr)
                syncPrimarySettingsUnifiedFromLegacy();
        },
        [this]() { validateTempCompTab(); },
        [this]() { refreshSettingsTabState(); }
    });
}

void MainWindow::showWorkTableContextMenu(QPoint pos)
{
    if (workModeTab_ == nullptr)
        return;

    QTableWidget* table = workModeTab_->Table();
    const auto row = workModeTab_->ResolveContextMenuRow(pos, deviceSessionManager_.SessionCount());
    if (!row.has_value())
        return;

    pollingOrchestrator_.Tabs().ShowWorkContextMenu({
        *row,
        pollBaseAddressCurrent_,
        kWorkDeviceCount,
        table,
        pos,
        this,
        activate_.HasAccess(app::core::access_keys::kTempComp),
        activate_.HasAccess(app::core::access_keys::kSystemInfo),
        activate_.HasAccess(app::core::access_keys::kCalibration),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int index) { return excludedRows_.contains(index); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).GetState().Connected; },
        [this](int index) -> std::optional<uint> {
            auto data = deviceSessionManager_.SessionAt(index).Result();
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).Capabilities(); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).ProtocolName(); },
        [this](int targetRow) {
            pollingOrchestrator_.Tabs().OpenTrendWindowForRow({
                targetRow,
                kWorkDeviceCount,
                pollBaseAddressCurrent_,
                [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); }
            });
        },
        [this](int requestedAbsoluteAddr,
               app::ui::systeminfo::SystemInfoWindow::ContextAction action,
               QWidget* dialogParent) {
            const SystemInfoActionContext actionContext{
                [this](int absoluteAddr) { return activePollingRowForAbsoluteAddr(absoluteAddr); },
                [this](int operationId, const QString& text, bool success) { emit dataSent(operationId, text, success); },
                [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
                [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); },
                [this](app::workflow::Mode mode, uint32_t index) {
                    operationOrchestrator_.EnqueueLoading(operationQueue_, mode, index, this);
                },
                this
            };
            handleSystemInfoContextAction(
                actionContext,
                requestedAbsoluteAddr,
                action,
                dialogParent);
        },
        [this](uint addr) { showResetDeviceMenu(addr); }
    });
}

void MainWindow::showCalibrationTableContextMenu(QPoint pos)
{
    if (calibrationTab_ == nullptr)
        return;

    QTableWidget* table = calibrationTab_->Table();
    const auto row = calibrationTab_->ResolveContextMenuRow(pos, deviceSessionManager_.SessionCount());
    if (!row.has_value())
        return;

    pollingOrchestrator_.Tabs().ShowCalibrationContextMenu({
        *row,
        pollBaseAddressCurrent_,
        kWorkDeviceCount,
        calibrationOrchestrator_.CurrentGasMix(),
        GasMixTable::GasMix2,
        GasMixTable::GasMix3,
        FLAG_CO_TYPE,
        table,
        pos,
        this,
        activate_.HasAccess(app::core::access_keys::kSystemInfo),
        activate_.HasAccess(app::core::access_keys::kCalibration),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int index) { return excludedRows_.contains(index); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).GetState().Connected; },
        [this](int index) -> std::optional<uint> {
            auto data = deviceSessionManager_.SessionAt(index).Result();
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).Capabilities(); },
        [this](int index) { return deviceSessionManager_.SessionAt(index).ProtocolName(); },
        [this](int index) -> std::optional<int> {
            auto data = deviceSessionManager_.SessionAt(index).Result();
            if (data == nullptr)
                return std::nullopt;
            return static_cast<int>(data->Type.SensorType);
        },
        [this, targetRow = *row]() {
            if (targetRow < 0 || targetRow >= activePollDeviceCount() || targetRow >= deviceSessionManager_.SessionCount())
                return;
            if (!canCalibratePollingRow(targetRow))
                return;
            workflow_.resetWriteCalibState();
            operationOrchestrator_.EnqueueLoading(
                operationQueue_,
                app::workflow::Mode::WriteCalib,
                static_cast<uint32_t>(targetRow),
                this);
        },
        [this](int requestedAbsoluteAddr,
               app::ui::systeminfo::SystemInfoWindow::ContextAction action,
               QWidget* dialogParent) {
            const SystemInfoActionContext actionContext{
                [this](int absoluteAddr) { return activePollingRowForAbsoluteAddr(absoluteAddr); },
                [this](int operationId, const QString& text, bool success) { emit dataSent(operationId, text, success); },
                [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
                [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); },
                [this](app::workflow::Mode mode, uint32_t index) {
                    operationOrchestrator_.EnqueueLoading(operationQueue_, mode, index, this);
                },
                this
            };
            handleSystemInfoContextAction(
                actionContext,
                requestedAbsoluteAddr,
                action,
                dialogParent);
        },
        [this](uint absoluteAddr) { showResetCalibrationMenu(absoluteAddr); },
        [this](uint addr) { showResetDeviceMenu(addr); }
    });
}

void MainWindow::initializeWindowUi()
{
    const QString debugSuffix =
#ifdef QT_DEBUG
        " [Debug]";
#else
        "";
#endif
    const QString windowTitle =
        QString(trMain("Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]%5"))
            .arg(VERSION_MAJOR)
            .arg(VERSION_MINOR)
            .arg(VERSION_MICRO)
            .arg(VERSION_BUILD)
            .arg(debugSuffix);

    mainWindowBootstrapFeature_.InitializeShell({
        this,
        ui_->tabWidget,
        ui_->actionResetDevices,
        ui_->toolBar,
        ui_->statusBar,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Status(),
        &statusBarCoordinator_,
        kStatusIoBlinkIntervalMs,
        kStatusIoActivityWindowMs,
        kStatusIndicatorLedSizePx,
        kStatusIndicatorWidthPx,
        kStatusIndicatorOffGray,
        windowTitle,
        QSize(900, 640),
        [this]() { setupWorkModeTabLayout(); },
        [this]() { setupPrimarySettingsTabLayout(); },
        [this]() { setupCalibrationTabLayout(); },
        [this]() { initializeAddressControlPanel(); }
    });

    if (ui_->toolBar != nullptr)
        ui_->toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    if (ui_->actionStart != nullptr)
    {
        ui_->actionStart->setText(trMain("Пуск"));
    }
    if (ui_->actionSettings != nullptr)
    {
        ui_->actionSettings->setText(trMain("Настройки"));
    }
    if (ui_->actionLicenseKey != nullptr)
    {
        ui_->actionLicenseKey->setText(trMain("Активация"));
    }
    if (ui_->actionAbout != nullptr)
    {
        ui_->actionAbout->setText(trMain("О программе"));
    }
    if (ui_->actionResetDevices != nullptr)
    {
        ui_->actionResetDevices->setText(trMain("Сброс"));
    }
}

void MainWindow::initializeAddressControlPanel()
{
    addressControlPanel_.Setup(ui_->tabWidget,
                              {
                                  [this](int value) {
                                      settingsAddressCurrent_ = value;
                                      onSettingsAddressChanged(value);
                                  },
                                  [this](int value) {
                                      const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
                                      pollDeviceCountCurrent_ = std::clamp(value, 1, maxCount);
                                      const int maxBase = std::max(1, 247 - (pollDeviceCountCurrent_ - 1));
                                      if (pollBaseAddressCurrent_ > maxBase)
                                          pollBaseAddressCurrent_ = maxBase;
                                      for (auto& sgitem : *deviceSessionManager_.Sessions())
                                          sgitem->Disconnect();
                                      applyPolledDeviceCountToTables();
                                      pollingOrchestrator_.Tabs().SyncSystemInfoPermissions({
                                          activate_.HasAccess(app::core::access_keys::kCalibration),
                                          activate_.HasAccess(app::core::access_keys::kLifeCounter),
                                          activate_.HasAccess(app::core::access_keys::kLifeCounter),
                                          [this](int absoluteAddr) { return isAbsoluteAddrInActivePollRange(absoluteAddr); }
                                      });
                                      updateAddressControlPanel();
                                  },
                                  [this]() {
                                      const int activeCount = activePollDeviceCount();
                                      const int minBase = 1;
                                      const int maxBase = std::max(1, 247 - (activeCount - 1));
                                      const int nextBaseAddress =
                                          std::clamp(pollBaseAddressCurrent_ - 1, minBase, maxBase);
                                      onPollBaseAddressChanged(nextBaseAddress);
                                  },
                                  [this]() {
                                      const int activeCount = activePollDeviceCount();
                                      const int minBase = 1;
                                      const int maxBase = std::max(1, 247 - (activeCount - 1));
                                      const int nextBaseAddress =
                                          std::clamp(pollBaseAddressCurrent_ + 1, minBase, maxBase);
                                      onPollBaseAddressChanged(nextBaseAddress);
                                  }
                              });
    updateAddressControlPanel();
}

int MainWindow::activePollDeviceCount() const
{
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    return std::clamp(pollDeviceCountCurrent_, 1, maxCount);
}

void MainWindow::cachePollingRowState(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)
{
    pollingTableOrchestrator_->CacheRowState({
        absoluteAddr,
        row,
        activePollDeviceCount(),
        noReply,
        deprecatedProtocol,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget
    });
}

void MainWindow::restorePollingRowsForCurrentRange()
{
    pollingTableOrchestrator_->RestoreRowsForCurrentRange({
        activePollDeviceCount(),
        pollBaseAddressCurrent_,
        &excludedRows_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Visuals(),
        [this]() { redrawAllPollingTables(); }
    });
}

void MainWindow::applyPollingRowVisibility()
{
    pollingTableOrchestrator_->ApplyRowVisibility({
        activePollDeviceCount(),
        &excludedRows_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Visuals()
    });
}

void MainWindow::toggleHideExcludedRowsInTables()
{
    const bool hidden = pollingTableOrchestrator_->ToggleHideExcludedRows({
        activePollDeviceCount(),
        &excludedRows_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Visuals()
    });

    statusBarCoordinator_.SetQuery(
        hidden
            ? trMain("Неопросные строки скрыты")
            : trMain("Неопросные строки показаны"));
}

void MainWindow::applyPolledDeviceCountToTables()
{
    const int count = activePollDeviceCount();
    pollDeviceCountCurrent_ = count;

    for (int row = 0; row < kWorkDeviceCount; ++row)
    {
        const bool active = row < count;
        if (!active && !excludedRows_.contains(row))
            excludedRows_.append(row);

        if (row >= count)
            pollingOrchestrator_.Visuals().SetNoReply(row, false);
    }

    applyPollingRowVisibility();
    restorePollingRowsForCurrentRange();
    refreshSignalCellsForCurrentRange();
    syncExcludedRowInteractivity();
}

void MainWindow::updateAddressControlPanel()
{
    const int tabIndex = ui_->tabWidget->currentIndex();
    const int activeCount = activePollDeviceCount();
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    const int maxBase = std::max(1, 247 - (activeCount - 1));
    pollBaseAddressCurrent_ = std::clamp(pollBaseAddressCurrent_, 1, maxBase);
    const int pollEnd = pollBaseAddressCurrent_ + activeCount - 1;
    addressControlPanel_.Refresh({
        tabIndex,
        Tabs::settingsTab,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        settingsAddressCurrent_,
        activeCount,
        maxCount,
        pollBaseAddressCurrent_,
        pollEnd,
        pollBaseAddressCurrent_ > 1,
        pollBaseAddressCurrent_ < maxBase
    });
}

void MainWindow::setupWorkModeTabLayout()
{
    if (workModeTab_ != nullptr)
        workModeTab_->SetupLayout();
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    if (primarySettingsTab_ == nullptr)
        return;

    buildPrimarySettingsUnifiedTable();
    syncPrimarySettingsUnifiedFromLegacy();
}

void MainWindow::buildPrimarySettingsUnifiedTable()
{
    if (primarySettingsTab_ == nullptr)
        return;

    primarySettingsTab_->SetupLayout(
        this,
        {
            [this]() { refreshSettingsTabState(); },
            [this]() { applySensorTypeDefaults(); },
            [this]() {
                validateTempCompTab();
                refreshSettingsTabState();
            }
        });
}

void MainWindow::ensurePrimaryReadOverlay()
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->UpdateReadOverlayGeometry();
}

void MainWindow::updatePrimaryReadOverlayGeometry()
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->UpdateReadOverlayGeometry();
}

void MainWindow::updatePrimaryReadOverlayText()
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->UpdateReadOverlayText();
}

void MainWindow::setPrimaryReadInProgress(bool active)
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->SetReadInProgress(active);
}

void MainWindow::applyPrimarySensorVisuals()
{
    syncPrimarySettingsUnifiedFromLegacy();
}

void MainWindow::syncPrimarySettingsUnifiedFromLegacy()
{
    if (primarySettingsTab_ == nullptr)
        return;

    primarySettingsTab_->SyncUnifiedFromLegacy({
        activate_.IsRegistered(),
        activate_.HasAccess(app::core::access_keys::kSerialNumber),
        activate_.HasAccess(app::core::access_keys::kThresholds),
        activate_.HasAccess(app::core::access_keys::kTempThresholds),
        activate_.HasAccess(app::core::access_keys::kTempComp),
        activate_.HasAccess(app::core::access_keys::kDeviceClass),
        activate_.HasAccess(app::core::access_keys::kSensorType)
    });
}

void MainWindow::syncPrimarySettingsLegacyFromUnified(int row)
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->SyncLegacyFromUnified(row);
}

void MainWindow::syncPrimarySettingsLegacyForVerification()
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->SyncLegacyForVerification();
}

void MainWindow::setupCalibrationTabLayout()
{
    if (calibrationTab_ == nullptr)
        return;

    calibrationTab_->SetupLayout();
    calibrationOrchestrator_.BindCurrentGasMixLabel(calibrationTab_->CurrentGasMixLabel());
}

void MainWindow::applyTableTypography()
{
    const std::array<QTableWidget*, 4> tables = {
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        ui_->methaneTableWidget,
        ui_->carbonMonoxideTableWidget
    };

    for (auto* table : tables)
    {
        if (table == nullptr)
            continue;

        QFont font = table->font();
        if (table == ui_->workModeTableWidget || table == ui_->calibrationTableWidget)
            font.setPointSize(std::max(font.pointSize(), 12));
        else
            font.setPointSize(std::max(font.pointSize(), 10));
        table->setFont(font);

        const int rowHeight = std::max(22, QFontMetrics(font).height() + 10);
        table->verticalHeader()->setDefaultSectionSize(rowHeight);
        table->verticalHeader()->setMinimumSectionSize(rowHeight);
    }

    auto normalizeDeviceTableVisuals = [](QTableWidget* table) {
        if (table == nullptr)
            return;

        const QFont tableFont = table->font();
        table->horizontalHeader()->setFont(tableFont);
        table->verticalHeader()->setFont(tableFont);
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
        table->verticalHeader()->setDefaultAlignment(Qt::AlignCenter);

        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* vHeaderItem = table->verticalHeaderItem(row);
            if (vHeaderItem == nullptr)
            {
                vHeaderItem = new QTableWidgetItem(QString::number(row + 1));
                table->setVerticalHeaderItem(row, vHeaderItem);
            }
            vHeaderItem->setFont(tableFont);
            vHeaderItem->setTextAlignment(Qt::AlignCenter);

            for (int col = 0; col < table->columnCount(); ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setFont(tableFont);
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };

    normalizeDeviceTableVisuals(ui_->workModeTableWidget);
    normalizeDeviceTableVisuals(ui_->calibrationTableWidget);
}

void MainWindow::syncExcludedRowInteractivity()
{
    pollingTableOrchestrator_->SyncExcludedRowInteractivity({
        ui_->calibrationTableWidget,
        activePollDeviceCount(),
        &excludedRows_,
        [this]() { updateCalibrateSelectedActionState(); }
    });
}

void MainWindow::setPollingRowExcluded(int row, bool exclude)
{
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const bool alreadyExcluded = excludedRows_.contains(row);
    if (exclude == alreadyExcluded)
        return;

    pollingOrchestrator_.Visuals().ClearRowStale(row);

    if (exclude)
    {
        if (!excludedRows_.contains(row))
            excludedRows_.append(row);
        if (row < ui_->workModeTableWidget->rowCount())
        {
            pollingOrchestrator_.RowStylePresenter().ClearRow(ui_->workModeTableWidget, row);
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->workModeTableWidget, row, ::ui::theme::kDisabled);
        }
        if (row < ui_->calibrationTableWidget->rowCount())
        {
            pollingOrchestrator_.RowStylePresenter().ClearRow(ui_->calibrationTableWidget, row);
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->calibrationTableWidget, row, ::ui::theme::kDisabled);
        }
    }
    else
    {
        excludedRows_.removeAll(row);
        pollingOrchestrator_.Visuals().SetNoReply(row, false);
        const int absoluteAddr = pollBaseAddressCurrent_ + row;
        pollingOrchestrator_.Signals().MarkSuccess(absoluteAddr);
        if (row < ui_->workModeTableWidget->rowCount())
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->workModeTableWidget, row, ::ui::theme::kNormal);
        if (row < ui_->calibrationTableWidget->rowCount())
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->calibrationTableWidget, row, ::ui::theme::kNormal);
    }

    // If the user excludedRows_ the currently processed row, abort pending wait
    // immediately instead of waiting for timeout to expire.
    if (exclude &&
        row == workflow_.pollIndex &&
        (workflow_.currentMode == app::workflow::Mode::WaitConnect ||
         workflow_.currentMode == app::workflow::Mode::WaitResponse))
    {
        workflow_.resetWaitConnectState();
        workflow_.currentMode = app::workflow::Mode::SendRequestData;
        pollingOrchestrator_.Cadence().CompleteCycle(false);
    }

    const int absoluteAddr = pollBaseAddressCurrent_ + row;
    pollingOrchestrator_.Signals().UpdateCellsForRow(row, absoluteAddr, activePollDeviceCount(), excludedRows_);

    applyPollingRowVisibility();
}

bool MainWindow::hasAnyConnectedPolledDevice()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount(); ++row)
    {
        if (excludedRows_.contains(row))
            continue;
        if (deviceSessionManager_.SessionAt(row).GetState().Connected)
            return true;
    }
    return false;
}

bool MainWindow::canCalibratePollingRow(int row)
{
    const int activeCount = activePollDeviceCount();
    if (row < 0 || row >= activeCount || row >= deviceSessionManager_.SessionCount())
        return false;
    if (excludedRows_.contains(row))
        return false;
    if (!deviceSessionManager_.SessionAt(row).GetState().Connected)
        return false;
    if (calibrationOrchestrator_.CurrentGasMix() == GasMixTable::GasMix3 && deviceSessionManager_.SessionAt(row).GetGasType() == FLAG_CO_TYPE)
        return false;
    return true;
}

void MainWindow::refreshActionButtonsState()
{
    const bool hasConnectedPolled = hasAnyConnectedPolledDevice();
    ui_->tempCorrButton->setEnabled(hasConnectedPolled);

    int selectedRowsCount = 0;
    int eligibleSelectedCount = 0;
    const auto* selectionModel = ui_->calibrationTableWidget->selectionModel();
    if (selectionModel != nullptr)
    {
        const auto rows = selectionModel->selectedRows();
        selectedRowsCount = rows.count();
        for (const QModelIndex& idx : rows)
        {
            if (canCalibratePollingRow(idx.row()))
                ++eligibleSelectedCount;
        }
    }

    const bool enabledByGas = ui_->calibrateSelectedButton->property("gas_enabled").toBool();
    const int activeCount = activePollDeviceCount();
    int polledEligibleCount = 0;
    for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount(); ++row)
    {
        if (canCalibratePollingRow(row))
            ++polledEligibleCount;
    }

    const bool useSelectedRows = selectedRowsCount > 1;
    ui_->calibrateSelectedButton->setText(useSelectedRows
                                         ? trMain("Градуировать выбранные")
                                         : trMain("Градуировать опрашиваемые"));

    const int targetCount = useSelectedRows ? eligibleSelectedCount : polledEligibleCount;
    const bool enabled = calibrationOrchestrator_.IsTableValid() && enabledByGas && targetCount > 0;
    ui_->calibrateSelectedButton->setEnabled(enabled);

    if (!calibrationOrchestrator_.IsTableValid())
        ui_->calibrateSelectedButton->setToolTip(trMain("Проверьте значения ПГС в таблицах: есть ошибки ввода."));
    else if (!hasConnectedPolled)
        ui_->calibrateSelectedButton->setToolTip(trMain("Нет опрашиваемых датчиков для градуировки."));
    else
    {
        const QString pgs = calibrationOrchestrator_.GasMixLabel(calibrationOrchestrator_.CurrentGasMix());

        if (useSelectedRows)
            ui_->calibrateSelectedButton->setToolTip(trMain("Градуировать выбранные датчики ") + pgs);
        else
            ui_->calibrateSelectedButton->setToolTip(trMain("Градуировать опрашиваемые датчики ") + pgs);
    }
}

void MainWindow::updateCalibrateSelectedActionState()
{
    refreshActionButtonsState();
    applyCalibrationSelectionHeaderHighlight();
}

void MainWindow::applyCalibrationSelectionHeaderHighlight()
{
    pollingOrchestrator_.HeaderPresenter().Apply(
        ui_->calibrationTableWidget,
        ui_->calibrationTableWidget != nullptr ? ui_->calibrationTableWidget->selectionModel() : nullptr,
        workflow_.pollIndex,
        excludedRows_,
        palette().color(QPalette::WindowText),
        palette().color(QPalette::Base),
        ::ui::theme::kRequest,
        ::ui::theme::kRequest);
}

domain::DeviceState MainWindow::sessionStateAt(int index)
{
    return deviceSessionManager_.SessionAt(index).GetState();
}

void MainWindow::sessionConnectAt(int index, int absoluteAddr)
{
    if (absoluteAddr < 0 || absoluteAddr > 255)
        return;
    deviceSessionManager_.SessionAt(index).Connect(static_cast<uint8_t>(absoluteAddr));
}

void MainWindow::sessionRequestDataAt(int index)
{
    deviceSessionManager_.SessionAt(index).GetData();
}

std::unique_ptr<protocol::model::SgitemData> MainWindow::sessionResultAt(int index)
{
    return deviceSessionManager_.SessionAt(index).Result();
}

device::DeviceCapabilities MainWindow::sessionCapabilitiesAt(int index)
{
    return deviceSessionManager_.SessionAt(index).Capabilities();
}

bool MainWindow::sessionIsDeprecatedProtocolAt(int index)
{
    return deviceSessionManager_.SessionAt(index).IsDeprecatedProtocol();
}

void MainWindow::refreshSignalCellsForCurrentRange(bool preserveExcluded)
{
    pollingOrchestrator_.Signals().RefreshCellsForCurrentRange(
        pollBaseAddressCurrent_,
        activePollDeviceCount(),
        excludedRows_,
        preserveExcluded);
}

void MainWindow::applySignalStatsSettings()
{
    const bool enabled = (appSettings_ != nullptr) ? appSettings_->SignalStatsEnabled : true;
    pollingOrchestrator_.Signals().ApplyEnabled(
        enabled,
        pollBaseAddressCurrent_,
        activePollDeviceCount(),
        excludedRows_);
}

void MainWindow::resetAllDevices()
{
    if (!deviceSessionManager_.IsPortOpen())
    {
        emit dataSent(0, trMain("Ошибка: COM-порт закрыт"), false);
        return;
    }

    // Broadcast reset must be immediate even while polling is in WaitConnect/WaitResponse.
    operationQueue_.Clear();
    workflow_.currentMode = app::workflow::Mode::SendRequestData;
    workflow_.resetWaitConnectState();
    pollingOrchestrator_.Cadence().Reset();
    startResetAllDevicesOperation();
}

std::optional<int> MainWindow::activePollingRowForAbsoluteAddr(int absoluteAddr) const
{
    const int baseAddr = pollBaseAddressCurrent_;
    const int row = absoluteAddr - baseAddr;
    const int activeCount = activePollDeviceCount();
    if (row < 0 || row >= activeCount || row >= kWorkDeviceCount)
        return std::nullopt;
    return row;
}

bool MainWindow::isAbsoluteAddrInActivePollRange(int absoluteAddr) const
{
    return activePollingRowForAbsoluteAddr(absoluteAddr).has_value();
}

void MainWindow::disconnectSessionForReset(int index)
{
    if (index < 0 || index >= deviceSessionManager_.SessionCount())
        return;

    deviceSessionManager_.SessionAt(index).Disconnect();
}

void MainWindow::disconnectPollingSessions()
{
    const int sessionCount = std::min(kDedicatedDeviceSessionIndex, deviceSessionManager_.SessionCount());
    for (int i = 0; i < sessionCount; ++i)
        deviceSessionManager_.SessionAt(i).Disconnect();
}

void MainWindow::disconnectAllSessionsForReset()
{
    for (auto& sgitem : *deviceSessionManager_.Sessions())
        sgitem->Disconnect();
}

void MainWindow::openTrendWindowForPollingRow(int row, int column)
{
    Q_UNUSED(column)

    if (excludedRows_.contains(row))
        return;

    pollingOrchestrator_.Tabs().OpenTrendWindowForRow({
        row,
        kWorkDeviceCount,
        pollBaseAddressCurrent_,
        [this](int index) { return deviceSessionManager_.SessionAt(index).Result(); }
    });
}

void MainWindow::showResetDeviceMenu(uint addr)
{
    operationQueue_.Clear();
    workflow_.currentMode = app::workflow::Mode::SendRequestData;
    workflow_.resetWaitConnectState();
    pollingOrchestrator_.Cadence().Reset();
    const int row = static_cast<int>(addr) - pollBaseAddressCurrent_;
    pollingOrchestrator_.Visuals().ClearPreservedRow(row);
    pollingOrchestrator_.Visuals().MarkRowStale(
        row,
        excludedRows_,
        [this](int targetRow) {
            return pollingOrchestrator_.Visuals().HasVisibleData(
                targetRow,
                ui_->workModeTableWidget,
                ui_->calibrationTableWidget);
        });
    redrawAllPollingTables();
    if (row >= 0)
    {
        pollingOrchestrator_.Signals().UpdateCellsForRow(row, static_cast<int>(addr), activePollDeviceCount(), excludedRows_);
    }
    operationOrchestrator_.EnqueueProgress(
        operationQueue_,
        app::workflow::Mode::ResetDevice,
        addr,
        trMain("Сброс датчиков"),
        1,
        this);
}

void MainWindow::showResetCalibrationMenu(uint absoluteAddr)
{
    const int index = static_cast<int>(absoluteAddr) - pollBaseAddressCurrent_;
    if (index < 0 || index >= activePollDeviceCount() || index >= deviceSessionManager_.SessionCount())
        return;

    auto buff = deviceSessionManager_.SessionAt(index).Result();

    if(buff == nullptr) return;

    QString text = trMain("Вы уверены, что хотите сбросить градуировку прибора № %1?");

    int r = QMessageBox::question(this, nullptr, text.arg(absoluteAddr),
                                  QMessageBox::Ok, QMessageBox::Cancel);
    if(r == QMessageBox::Ok)
    {
        operationOrchestrator_.EnqueueLoading(
            operationQueue_,
            app::workflow::Mode::ResetCalibration,
            static_cast<uint32_t>(index),
            this);
    }
}

void MainWindow::startTemperatureCorrection()
{
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (excludedRows_.contains(i))
            ++excludedInCalibrationRange;
    }
    if (excludedInCalibrationRange != kCalibrationDeviceCount)
    {
        if (calibrationTab_ != nullptr)
        {
            calibrationTab_->SetActionFeedback(
                trMain("Температурная правка запущена..."),
                app::ui::tabs::CalibrationTab::FeedbackTone::Info);
        }
        operationOrchestrator_.EnqueueProgress(
            operationQueue_,
            app::workflow::Mode::WriteTempData,
            std::nullopt,
            trMain("Корректировка температуры"),
            kCalibrationDeviceCount - excludedInCalibrationRange,
            this);
    }
}

void MainWindow::startResetDeviceOperation(int baseAddr)
{
    app::presentation::presenters::ResetPresenter::ResetDeviceContext context{
        workflow_,
        baseAddr,
        deviceSessionManager_.SessionCount(),
        kResetDeviceTimeoutTicks,
        [this](int index) { return sessionStateAt(index); },
        [this](int index) { disconnectSessionForReset(index); },
        [this](int index) { deviceSessionManager_.SessionAt(index).ResetDevice(); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); },
        [this](const QString& text) { pollingOrchestrator_.Status().SetOperationPending(statusBarCoordinator_, text); },
        [this]() {
            pollDriverFeature_.SchedulePollingResumeDelay(
                QDateTime::currentMSecsSinceEpoch(),
                kBroadcastResetPollHoldMs);
        }
    };
    operationOrchestrator_.ResetPresenter().TickResetDevice(context);
}

void MainWindow::startResetAllDevicesOperation()
{
    const int operationId = operationOrchestrator_.AllocateOperationId();
    workflow_.state.uiOperationId = operationId;

    operationQueue_.Clear();
    pollingOrchestrator_.Cadence().Reset();
    workflow_.currentMode = app::workflow::Mode::SendRequestData;
    workflow_.resetWaitConnectState();
    statusBarCoordinator_.SetQuery(trMain("Широковещательный сброс датчиков"));
    pollingOrchestrator_.Visuals().ClearAllPreserved();
    pollingOrchestrator_.Visuals().MarkRowsStaleForActiveRange(
        activePollDeviceCount(),
        excludedRows_,
        [this](int row) {
            return pollingOrchestrator_.Visuals().HasVisibleData(
                row,
                ui_->workModeTableWidget,
                ui_->calibrationTableWidget);
        });
    redrawAllPollingTables();
    refreshSignalCellsForCurrentRange(true);

    disconnectAllSessionsForReset();
    deviceSessionManager_.ResetDeviceBroadcast();
    disconnectAllSessionsForReset();

    const bool pollTimerWasActive = (pollTimer_ != nullptr && pollTimer_->isActive());
    if (pollTimer_ != nullptr && !pollTimer_->isActive())
        pollTimer_->start(kPollDriverTickMs);
    pollDriverFeature_.BeginBroadcastReset(
        pollTimerWasActive,
        QDateTime::currentMSecsSinceEpoch() + 1500);
}

void MainWindow::redrawPollingTableForTab(int tabIndex)
{
    pollingTableOrchestrator_->RedrawTableForTab({
        tabIndex,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        {
            ui_->workModeTableWidget,
            workflow_.pollIndex,
            &excludedRows_,
            &pollingOrchestrator_.Visuals(),
            &pollingOrchestrator_.RowStylePresenter(),
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).GetState().Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
            },
            {}
        },
        {
            ui_->calibrationTableWidget,
            workflow_.pollIndex,
            &excludedRows_,
            &pollingOrchestrator_.Visuals(),
            &pollingOrchestrator_.RowStylePresenter(),
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).GetState().Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
            },
            [this]() { applyCalibrationSelectionHeaderHighlight(); }
        }
    });
}

void MainWindow::redrawPollingRows(QTableWidget* table)
{
    pollingTableOrchestrator_->RedrawRows({
        table,
        workflow_.pollIndex,
        &excludedRows_,
        &pollingOrchestrator_.Visuals(),
        &pollingOrchestrator_.RowStylePresenter(),
        [this](int row) {
            return row >= 0 &&
                   row < deviceSessionManager_.SessionCount() &&
                   deviceSessionManager_.SessionAt(row).GetState().Connected;
        },
        [this](int row) {
            return row >= 0 &&
                   row < deviceSessionManager_.SessionCount() &&
                   deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
        },
        table == ui_->calibrationTableWidget
            ? std::function<void()>([this]() { applyCalibrationSelectionHeaderHighlight(); })
            : std::function<void()>()
    });
}

void MainWindow::redrawAllPollingTables()
{
    pollingTableOrchestrator_->RedrawAllTables({
        {
            ui_->workModeTableWidget,
            workflow_.pollIndex,
            &excludedRows_,
            &pollingOrchestrator_.Visuals(),
            &pollingOrchestrator_.RowStylePresenter(),
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).GetState().Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
            },
            {}
        },
        {
            ui_->calibrationTableWidget,
            workflow_.pollIndex,
            &excludedRows_,
            &pollingOrchestrator_.Visuals(),
            &pollingOrchestrator_.RowStylePresenter(),
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).GetState().Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
            },
            [this]() { applyCalibrationSelectionHeaderHighlight(); }
        }
    });
}

app::features::RangeWriteFeature::Context MainWindow::buildRangeWriteContext(int addr)
{
    app::features::RangeWriteFeature::Context context{};
    context.mode = workflow_.currentMode;
    context.addr = addr;
    context.workflow = &workflow_;
    context.excluded = &excludedRows_;
    context.deviceCount = deviceSessionManager_.SessionCount();
    context.activePollDeviceCount = activePollDeviceCount();
    context.currentGasMix = calibrationOrchestrator_.CurrentGasMix();
    context.orgId = static_cast<uint>(activate_.GetOrgID());
    context.tempValue = ui_->TempSpinBox->value();
    context.defaultLife = ::ui::theme::kDefaultLife;
    context.resetCalibrationDrainTicks = kResetCalibrationDrainTicks;
    context.refreshActionButtonsState = [this]() { refreshActionButtonsState(); };
    context.ensureExclusiveWriteWindow = [this](int index) { return ensureExclusiveWriteWindow(index); };
    context.getState = [this](int index) { return sessionStateAt(index); };
    context.getGasType = [this](int index) { return deviceSessionManager_.SessionAt(index).GetGasType(); };
    context.connectDevice = [this](int index, int absoluteAddr) { sessionConnectAt(index, absoluteAddr); };
    context.requestData = [this](int index) { sessionRequestDataAt(index); };
    context.getResult = [this](int index) { return sessionResultAt(index); };
    context.setTempCorr = [this](int index, int8_t temp) { deviceSessionManager_.SessionAt(index).SetTempCorr(temp); };
    context.gasMixValuesForSensor = [this](int sensorType) { return calibrationOrchestrator_.GasMixValuesForSensor(*appSettings_, sensorType); };
    context.setGasMix1 = [this](int index, numeric::fixed value, uint orgId) {
        deviceSessionManager_.SessionAt(index).SetGasMixSettings1(value, orgId);
    };
    context.setGasMix2 = [this](int index, numeric::fixed value, uint orgId) {
        deviceSessionManager_.SessionAt(index).SetGasMixSettings2(value, orgId);
    };
    context.setGasMix3 = [this](int index, numeric::fixed value, uint orgId) {
        deviceSessionManager_.SessionAt(index).SetGasMixSettings3(value, orgId);
    };
    context.resetCounters = [this](int index) { deviceSessionManager_.SessionAt(index).ResetCounters(); };
    context.setPrimarySettings = [this](int index, const domain::PrimarySettings& settings) {
        deviceSessionManager_.SessionAt(index).SetPrimarySettings(settings);
    };
    context.disconnectSession = [this](int index) { deviceSessionManager_.SessionAt(index).Disconnect(); };
    context.resetCalibration = [this](int index) { deviceSessionManager_.SessionAt(index).ResetCalibration(); };
    context.isBusIdle = [this]() { return isBusIdle(); };
    context.verifyData = [this](bool success) { emitVerifyDataForCurrentOperation(success); };
    context.releaseExclusiveWriteWindow = [this]() { releaseExclusiveWriteWindow(); };
    context.refreshActionButtons = [this]() { refreshActionButtonsState(); };
    context.onDataSent = [this](const QString& text, bool success) {
        emitDataSentForCurrentOperation(text, success);
    };
    context.onEndSending = [this]() { emitEndDataSendingForCurrentOperation(); };
    context.setPendingStatus = [this](const QString& text) {
        pollingOrchestrator_.Status().SetOperationPending(statusBarCoordinator_, text);
    };
    context.onResetDevice = [this](int baseAddr) { startResetDeviceOperation(baseAddr); };
    context.onResetAllDevices = [this]() { startResetAllDevicesOperation(); };
    return context;
}

void MainWindow::tickRangeWriteOperation(int addr)
{
    auto context = buildRangeWriteContext(addr);
    operationOrchestrator_.TickRangeWrite(context, calibrationOrchestrator_);
}

void MainWindow::togglePollingRowInclusion(int row)
{
    if (pollingOrchestrator_.HeaderDragSelection().ConsumeSuppressNextClick())
        return;

    const int maxRowsForTab = activePollDeviceCount();
    if (row < 0 || row >= maxRowsForTab)
        return;

    const bool nowExcluded = !excludedRows_.contains(row);
    setPollingRowExcluded(row, nowExcluded);

    const int tabIndex = ui_->tabWidget->currentIndex();
    if (tabIndex == Tabs::workModeTab)
        redrawPollingRows(ui_->workModeTableWidget);
    else if (tabIndex == Tabs::calibrationTab)
        redrawPollingRows(ui_->calibrationTableWidget);
    syncExcludedRowInteractivity();

    if (tabIndex == Tabs::calibrationTab)
        refreshCalibrationSelection();
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->HandleViewportEvent(watched, event);
        primarySettingsTab_->HandleSpinSyncArming(watched, event, kPrimarySpinButtonWidthPx);
    }

    const app::presentation::controllers::HeaderDragSelectionController::Context context{
        ui_->workModeTableWidget->verticalHeader(),
        ui_->calibrationTableWidget->verticalHeader(),
        [this](QHeaderView*) { return activePollDeviceCount(); },
        [this](int start, int end, QHeaderView*, bool excludeRange) {
            for (int row = start; row <= end; ++row)
                setPollingRowExcluded(row, excludeRange);
            const int tabIndex = ui_->tabWidget->currentIndex();
            redrawPollingTableForTab(tabIndex);
            syncExcludedRowInteractivity();
            if (tabIndex == Tabs::calibrationTab)
                refreshCalibrationSelection();
        }};
    pollingOrchestrator_.HeaderDragSelection().HandleEvent(watched, event, context);

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::tabChanged(int index)
{
    const int previousTabIndex = lastTabIndex_;

    if (index != Tabs::settingsTab)
        cancelPrimaryReadRequest();

    if (index == Tabs::settingsTab && primarySettingsTab_ != nullptr)
        primarySettingsTab_->ClearActionFeedback();
    if (index == Tabs::calibrationTab && calibrationTab_ != nullptr)
        calibrationTab_->ClearActionFeedback();

    app::presentation::controllers::TabFlowCoordinator::Context context{
        index,
        lastTabIndex_,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        kDedicatedDeviceSessionIndex,
        kPollDriverTickMs,
        workflow_.pollIndex,
        [this](int sessionIndex) {
            if (sessionIndex >= 0 && sessionIndex < deviceSessionManager_.SessionCount())
                deviceSessionManager_.SessionAt(sessionIndex).Disconnect();
        },
        [this](int tabIndex) -> QTableWidget* {
            if (tabIndex == Tabs::workModeTab)
                return ui_->workModeTableWidget;
            if (tabIndex == Tabs::calibrationTab)
                return ui_->calibrationTableWidget;
            return nullptr;
        },
        [this](QTableWidget* table, bool clear) { resetTableVHeader(table, clear); },
        [this]() { pollingOrchestrator_.Cadence().Reset(); },
        [this]() { workflow_.currentMode = app::workflow::Mode::SendRequestData; },
        [this](int intervalMs) { pollTimer_->start(intervalMs); },
        [this, index, previousTabIndex]() {
            if (previousTabIndex == Tabs::settingsTab)
            {
                workflow_.resetWaitConnectState();
                disconnectPollingSessions();
            }
            pollingOrchestrator_.Visuals().MarkRowsStaleForActiveRange(
                activePollDeviceCount(),
                excludedRows_,
                [this](int row) {
                    return pollingOrchestrator_.Visuals().HasVisibleData(
                        row,
                        ui_->workModeTableWidget,
                        ui_->calibrationTableWidget);
                });
            redrawAllPollingTables();
            refreshSignalCellsForCurrentRange();
            const qint64 idleWaitMs =
                (previousTabIndex == Tabs::settingsTab) ? kSettingsToPollingIdleWaitMs : kPollingTabEntryIdleWaitMs;
            pollDriverFeature_.MarkPollingTabEntered(
                index,
                pollBaseAddressCurrent_,
                activePollDeviceCount(),
                QDateTime::currentMSecsSinceEpoch(),
                idleWaitMs);
        },
        [this](int tabIndex, QTableWidget* table) {
            workflow_.state.connectProbeBudget = 0;
            workflow_.state.transientNoReplyBudget = 0;
            pollingOrchestrator_.Signals().ResetScheduling();
            redrawPollingRows(table);
            syncExcludedRowInteractivity();
            applyPolledDeviceCountToTables();
            if (tabIndex == Tabs::calibrationTab)
                refreshCalibrationSelection();
            updateAddressControlPanel();
            refreshActionButtonsState();
        },
        [this](int) {
            updateAddressControlPanel();
            refreshActionButtonsState();
        }};
    pollingOrchestrator_.TabFlow().HandleTabChanged(context);
}

void MainWindow::resetTableVHeader(QTableWidget* table, bool clear)
{
    if (table == nullptr)
        return;

    int row = pollBaseAddressCurrent_;
    for (int i = 0; i < table->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        auto* headerItem = table->verticalHeaderItem(i);
        if (headerItem != nullptr)
            headerItem->setText(str);
    }
}
void MainWindow::onSettingsAddressChanged(int value)
{
    settingsAddressCurrent_ = value;
    if (kDedicatedDeviceSessionIndex < 0 || kDedicatedDeviceSessionIndex >= deviceSessionManager_.SessionCount())
        return;
    deviceSessionManager_.SessionAt(kDedicatedDeviceSessionIndex).Disconnect();
    updateAddressControlPanel();
}

void MainWindow::onPollBaseAddressChanged(int value)
{
    pollBaseAddressCurrent_ = value;
    pollingOrchestrator_.Visuals().ClearAllStale();
    pollingOrchestrator_.Visuals().ClearAllPreserved();

    for (auto& sgitem : *deviceSessionManager_.Sessions())
        sgitem->Disconnect();

    pollingOrchestrator_.Tabs().SyncSystemInfoPermissions({
        activate_.HasAccess(app::core::access_keys::kCalibration),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        activate_.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int absoluteAddr) { return isAbsoluteAddrInActivePollRange(absoluteAddr); }
    });
    tabChanged(ui_->tabWidget->currentIndex());
    restorePollingRowsForCurrentRange();
    refreshSignalCellsForCurrentRange();
    updateAddressControlPanel();
}

void MainWindow::startCalibration()
{
    if (!calibrationOrchestrator_.IsTableValid())
        return;

    QVector<int> selectedRowsRaw;
    QVector<int> selectedRowsEligible;
    const auto selected = ui_->calibrationTableWidget->selectionModel()->selectedRows();
    for (const QModelIndex& idx : selected)
    {
        const int row = idx.row();
        if (row < 0 || row >= kCalibrationDeviceCount)
            continue;
        if (!selectedRowsRaw.contains(row))
            selectedRowsRaw.append(row);
        if (canCalibratePollingRow(row) && !selectedRowsEligible.contains(row))
            selectedRowsEligible.append(row);
    }
    std::sort(selectedRowsRaw.begin(), selectedRowsRaw.end());
    std::sort(selectedRowsEligible.begin(), selectedRowsEligible.end());

    const bool useSelectedRowsMode = selectedRowsRaw.size() > 1;
    operationOrchestrator_.ResetRangeWriteBatchState(workflow_);
    QVector<int> targetRows;
    int progressTotal = 0;
    if (useSelectedRowsMode)
    {
        targetRows = selectedRowsEligible;
        operationOrchestrator_.CalibrationTargetRows() = targetRows;
        progressTotal = targetRows.count();
    }
    else
    {
        const int activeCount = activePollDeviceCount();
        for (int row = 0; row < activeCount && row < kCalibrationDeviceCount; ++row)
        {
            if (canCalibratePollingRow(row))
                targetRows.append(row);
            if (!excludedRows_.contains(row))
                ++progressTotal;
        }
    }

    if ((useSelectedRowsMode && targetRows.isEmpty()) || progressTotal <= 0)
        return;

    if (calibrationTab_ != nullptr)
    {
        calibrationTab_->SetActionFeedback(
            useSelectedRowsMode
                ? trMain("Градуировка выбранных датчиков запущена...")
                : trMain("Градуировка диапазона запущена..."),
            app::ui::tabs::CalibrationTab::FeedbackTone::Info);
    }

    operationOrchestrator_.EnqueueProgress(
        operationQueue_,
        app::workflow::Mode::WriteCalibAll,
        std::nullopt,
        trMain("Градуировка датчиков"),
        progressTotal,
        this);
}

void MainWindow::startWriteOperation()
{
    const int operationId = operationOrchestrator_.AllocateOperationId();
    operationOrchestrator_.ShowLoading(operationId, this);
    if(ui_->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        if (primarySettingsTab_ != nullptr)
        {
            primarySettingsTab_->SetActionFeedback(
                trMain("Подготовка записи настроек..."),
                app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
        }
        handleSettingsTabWrite(operationId);
    }
    else
    {
        if (calibrationTab_ != nullptr)
        {
            calibrationTab_->SetActionFeedback(
                trMain("Подготовка записи..."),
                app::ui::tabs::CalibrationTab::FeedbackTone::Info);
        }
        handleCalibrationTabWrite(operationId);
    }
}

void MainWindow::handleSettingsTabWrite(int uiOperationId)
{
    app::presentation::settings::PrimarySettingsCoordinator::WriteContext context;
    context.feature = &primarySettingsOrchestrator_.Feature();
    context.verifySettings = [this]() {
        isPrimarySettingsTableValid_ = validatePrimarySettingsTab();
        return isPrimarySettingsTableValid_;
    };
    context.textAtRow = [this](int row) { return primarySettingsValueAt(row); };
    context.makeWriteContext = [this](const std::function<QString(int)>& textAtRow) {
        return primarySettingsOrchestrator_.MakeWriteContext(
            activate_,
            primarySettingsTab_.get(),
            isTempCompTableValid_,
            ui_->resetCheckBox->isChecked(),
            ui_->lifeCounterSpinBox->value(),
            textAtRow);
    };
    context.onWriteResult = [this](const app::features::primarysettings::PrimarySettingsFeature::WriteResult& result) {
        pendingPrimarySettings_ = result.primarySettings;
        pendingTempCompSettings_ = result.tempComp;
        shouldWriteTempCompAfterPrimary_ = result.writeTempCompAfterPrimary;
    };
    context.onVerifyData = [this](bool success) { emitVerifyDataForCurrentOperation(success); };
    context.enqueueWriteSettings = [this, uiOperationId]() {
        operationOrchestrator_.Enqueue(operationQueue_, app::workflow::Mode::WriteSettings, std::nullopt, uiOperationId);
    };
    if (!primarySettingsOrchestrator_.Coordinator().HandleWrite(context) && primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->SetActionFeedback(
            trMain("Проверьте заполнение полей перед записью."),
            app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
    }
}

void MainWindow::handleCalibrationTabWrite(int uiOperationId)
{
    operationOrchestrator_.Enqueue(
        operationQueue_,
        app::workflow::Mode::WriteCalib,
        sender()->property("row").toUInt(),
        uiOperationId);
}

QString MainWindow::primarySettingsValueAt(int row) const
{
    return primarySettingsTab_ == nullptr ? QString() : primarySettingsTab_->ValueAt(row);
}

void MainWindow::emitVerifyDataForCurrentOperation(bool success)
{
    const int operationId = std::max(0, workflow_.state.uiOperationId);
    emit verifyData(operationId, success);
    workflow_.state.uiOperationId = 0;
}

void MainWindow::emitDataSentForCurrentOperation(const QString& text, bool success)
{
    const int operationId = std::max(0, workflow_.state.uiOperationId);
    emit dataSent(operationId, text, success);
}

void MainWindow::emitEndDataSendingForCurrentOperation()
{
    const int operationId = std::max(0, workflow_.state.uiOperationId);
    emit endDataSending(operationId);
    workflow_.state.uiOperationId = 0;
}

void MainWindow::showTempCompChartForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount || row >= deviceSessionManager_.SessionCount())
        return;

    const int absoluteAddr = pollBaseAddressCurrent_ + row;
    const auto state = deviceSessionManager_.SessionAt(row).GetState();
    auto data = deviceSessionManager_.SessionAt(row).Result();
    app::ui::services::TempCompChartService::Context context;
    context.parent = this;
    context.absoluteAddr = absoluteAddr;
    context.portOpen = deviceSessionManager_.IsPortOpen();
    context.connected = state.Connected;
    context.data = data.get();
    context.capabilities = deviceSessionManager_.SessionAt(row).Capabilities();
    context.createIfMissing = true;
    pollingOrchestrator_.Tabs().ShowTempCompChart(context);
}

void MainWindow::cancelPrimaryReadRequest()
{
    primarySettingsOrchestrator_.ReadFlow().Cancel({
        [this](bool active) { setPrimaryReadInProgress(active); },
        [this]() { releaseExclusiveWriteWindow(); }
    });
}

void MainWindow::startPrimarySettingsRead()
{
    const int index = kDedicatedDeviceSessionIndex;
    if (index < 0 || index >= deviceSessionManager_.SessionCount())
        return;

    const int targetAddr = settingsAddressCurrent_;
    if (primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->SetActionFeedback(
            targetAddr == 0
                ? trMain("Чтение широковещательных настроек...")
                : trMain("Чтение настроек датчика..."),
            app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
    }
    primarySettingsOrchestrator_.ReadFlow().Start({
        this,
        Tabs::settingsTab,
        index,
        deviceSessionManager_.SessionCount(),
        targetAddr,
        25,
        80,
        [this]() { return ui_->tabWidget->currentIndex(); },
        [this](int targetIndex) { return ensureExclusiveWriteWindow(targetIndex); },
        [this](int sessionIndex) -> device::IDeviceSession* {
            if (sessionIndex < 0 || sessionIndex >= deviceSessionManager_.SessionCount())
                return nullptr;
            return &deviceSessionManager_.SessionAt(sessionIndex);
        },
        [this]() { pollingOrchestrator_.Status().PulseTx(); },
        [this]() {
            emit verifyData(0, false);
        },
        [this](int) {
            if (primarySettingsTab_ != nullptr)
            {
                primarySettingsTab_->SetActionFeedback(
                    trMain("Выберите сетевой адрес датчика."),
                    app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
            }
            statusBarCoordinator_.SetQuery(
                QString(trMain("<span style=\"color:#b26a00; font-weight:600;\">Выберите сетевой адрес датчика</span>")));
        },
        [this](int addr) {
            if (primarySettingsTab_ != nullptr)
            {
                primarySettingsTab_->SetActionFeedback(
                    trMain("Нет ответа на чтение настроек."),
                    app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
            }
            statusBarCoordinator_.SetQuery(
                QString(trMain("<span style=\"color:#b42318; font-weight:600;\">Запрос к датчику %1: обрыв</span>"))
                    .arg(addr));
        },
        [this](const device::DeviceSnapshot& snapshot) {
            app::presentation::settings::PrimarySettingsCoordinator::ReadContext context;
            context.feature = &primarySettingsOrchestrator_.Feature();
            context.snapshot = snapshot;
            context.makeReadContext = [this](bool isDeprecated) {
                return primarySettingsOrchestrator_.MakeReadContext(primarySettingsTab_.get(), isDeprecated);
            };
            context.onReadResult = [this](const app::features::primarysettings::PrimarySettingsFeature::ReadResult& result) {
                pollingOrchestrator_.Status().SetResponseOk();
                if (primarySettingsTab_ != nullptr)
                    primarySettingsTab_->ApplyReadResult(result);
                if (primarySettingsTab_ != nullptr)
                {
                    primarySettingsTab_->SetActionFeedback(
                        trMain("Настройки успешно считаны."),
                        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success);
                }
            };
            context.onFinalizeRead = [this]() { finalizePrimarySettingsRead(); };
            return primarySettingsOrchestrator_.Coordinator().HandleRead(context);
        },
        {
            [this](bool active) { setPrimaryReadInProgress(active); },
            [this]() { releaseExclusiveWriteWindow(); }
        }
    });
}

void MainWindow::finalizePrimarySettingsRead()
{
    app::presentation::settings::PrimarySettingsCoordinator::FinalizeReadContext context;
    context.syncUnifiedFromLegacy = [this]() { syncPrimarySettingsUnifiedFromLegacy(); };
    context.verifyTempComp = [this]() { validateTempCompTab(); };
    context.refreshWriteAvailability = [this]() { refreshSettingsWriteAvailability(); };
    primarySettingsOrchestrator_.Coordinator().FinalizeRead(context);
    primarySettingsOrchestrator_.ReadFlow().Finish({
        [this](bool active) { setPrimaryReadInProgress(active); },
        [this]() { releaseExclusiveWriteWindow(); }
    });
}

void MainWindow::initializeHotkeys()
{
    nextTabShortcut_ = new QShortcut(this);
    nextTabShortcut_->setKey(Qt::CTRL | Qt::Key_Tab);
    connect(nextTabShortcut_, SIGNAL(activated()), SLOT(switchToNextTab()));
}

void MainWindow::switchToNextTab()
{
    int count = ui_->tabWidget->count();
    int index = ui_->tabWidget->currentIndex();
    if(index == count - 1)
        ui_->tabWidget->setCurrentIndex(0);
    else
        ui_->tabWidget->setCurrentIndex(++index);
}

void MainWindow::loadAppSettings()
{
    appSettings_ = std::make_unique<app::core::Settings>();

    calibrationOrchestrator_.SetGasMixTableValues(*appSettings_, ui_->methaneTableWidget, ui_->carbonMonoxideTableWidget);
}

void MainWindow::refreshCalibrationSelection()
{
    calibrationOrchestrator_.RefreshGasMixSelection(
        ui_->setGasMix1RadioButton->isChecked(),
        ui_->setGasMix2RadioButton->isChecked(),
        ui_->setGasMix3RadioButton->isChecked(),
        [this](bool enable) { ui_->calibrateSelectedButton->setProperty("gas_enabled", enable); },
        [this]() { updateCalibrateSelectedActionState(); });
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    pollingOrchestrator_.Status().ShowActionResultToast(this, statusBarCoordinator_, text, success);

    if (ui_->tabWidget->currentIndex() == Tabs::settingsTab && primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->SetActionFeedback(
            text,
            success ? app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success
                    : app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
    }
    else if (ui_->tabWidget->currentIndex() == Tabs::calibrationTab && calibrationTab_ != nullptr)
    {
        calibrationTab_->SetActionFeedback(
            text,
            success ? app::ui::tabs::CalibrationTab::FeedbackTone::Success
                    : app::ui::tabs::CalibrationTab::FeedbackTone::Error);
    }
}

bool MainWindow::isBusIdle()
{
    return deviceSessionManager_.IsTransportIdle();
}

bool MainWindow::ensureExclusiveWriteWindow(int targetIndex)
{
    if (targetIndex < 0 || targetIndex >= deviceSessionManager_.SessionCount())
        return false;

    if (!exclusiveWriteWindowActive_ || exclusiveWriteWindowTarget_ != targetIndex)
    {
        for (int i = 0; i < deviceSessionManager_.SessionCount(); ++i)
        {
            if (i == targetIndex)
                continue;
            deviceSessionManager_.SessionAt(i).Disconnect();
        }
        exclusiveWriteWindowActive_ = true;
        exclusiveWriteWindowTarget_ = targetIndex;
        workflow_.resetWaitConnectState();
        return false;
    }

    if (!isBusIdle())
    {
        ++workflow_.state.waitConnectTicks;
        return false;
    }

    workflow_.resetWaitConnectState();
    return true;
}

void MainWindow::releaseExclusiveWriteWindow()
{
    exclusiveWriteWindowActive_ = false;
    exclusiveWriteWindowTarget_ = -1;
    workflow_.resetWaitConnectState();
}

void MainWindow::applySensorTypeDefaults()
{
    auto* primaryTable = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
    auto* sensorCombo = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->SensorTypeCombo();
    if (primaryTable == nullptr)
        return;

    const auto setPrimary = [this](int row, const QString& value) {
        auto* item = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table()->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };

    const bool methaneSelected = sensorTypeFromCombo(sensorCombo) == UiSensorType::CH4;
    if (!methaneSelected)
    {
        setPrimary(kPrimaryRowThreshold1, QString::number(appSettings_->CarbonMonoxideThreshold1));
        setPrimary(kPrimaryRowThreshold2, QString::number(appSettings_->CarbonMonoxideThreshold2));
        setPrimary(kPrimaryRowOverload, QString::number(appSettings_->CarbonMonoxideOverload));
    }
    else
    {
        setPrimary(kPrimaryRowThreshold1, QString::number(appSettings_->MethaneThreshold1));
        setPrimary(kPrimaryRowThreshold2, QString::number(appSettings_->MethaneThreshold2));
        setPrimary(kPrimaryRowOverload, QString::number(appSettings_->MethaneOverload));
        setPrimary(kPrimaryRowTempThreshold1, QString::number(40));
        setPrimary(kPrimaryRowTempThreshold2, QString::number(70));
        setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        setPrimary(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));
    }

    syncPrimarySettingsUnifiedFromLegacy();
    validateTempCompTab();
    refreshSettingsTabState();
}

void MainWindow::applyDefaultLifeCounter()
{
    ui_->lifeCounterSpinBox->setValue(::ui::theme::kDefaultLife);
}

void MainWindow::refreshSettingsTabState()
{
    refreshSettingsWriteAvailability();
}

void MainWindow::refreshSettingsWriteAvailability()
{
    ui_->writeSettingsButton->setEnabled(validatePrimarySettingsTab());
}

bool MainWindow::validatePrimarySettingsTab()
{
    auto* primaryTable = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
    if (primaryTable == nullptr)
    {
        isPrimarySettingsTableValid_ = false;
        return false;
    }

    QScopedValueRollback<bool> syncGuard(primarySettingsTab_->SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    syncPrimarySettingsLegacyForVerification();

    auto itemAt = [this](int row) -> QTableWidgetItem* {
        auto* table = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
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
    const auto context = primarySettingsOrchestrator_.MakeValidationContext(
        activate_,
        primarySettingsTab_.get(),
        ::ui::theme::kNormal,
        ::ui::theme::kError,
        textAt,
        setRowColor);

    const auto result = primarySettingsOrchestrator_.Feature().Validate(context);
    isTempCompTableValid_ = result.tempCompTableOk;
    isPrimarySettingsTableValid_ = result.settingsTableOk;
    return isPrimarySettingsTableValid_;
}

void MainWindow::verifyCalibrationTables()
{
    calibrationOrchestrator_.VerifyTables(*appSettings_, ui_->methaneTableWidget, ui_->carbonMonoxideTableWidget);
    refreshCalibrationSelection();
}

void MainWindow::validateTempCompTab()
{
    auto* primaryTable = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
    if (primaryTable == nullptr)
    {
        isTempCompTableValid_ = false;
        return;
    }

    QScopedValueRollback<bool> syncGuard(primarySettingsTab_->SyncInProgressRef(), true);
    QSignalBlocker tableBlock(primaryTable);

    auto itemAt = [this](int row) -> QTableWidgetItem* {
        return primarySettingsTab_->Table()->item(row, 1);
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

    const auto result = primarySettingsOrchestrator_.Feature().ValidateTempComp(context);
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
    isTempCompTableValid_ = result.tempCompTableOk;
}

template <typename T>
std::unique_ptr<std::vector<TableItem<T>>> MainWindow::getTableItems(QTableWidget* table, int row)
{
    int columnCount = table->columnCount();
    auto items = std::unique_ptr<std::vector<TableItem<T>>>(new std::vector<TableItem<T>>());

    for(int i = 0; i < columnCount; i++ )
    {
        QTableWidgetItem* tableItem = table->item(row, i);
        if (tableItem == nullptr)
        {
            tableItem = new QTableWidgetItem();
            table->setItem(row, i, tableItem);
        }

        TableItem<T> item;
        if (typeid(T) == typeid(int))
            item.value = QLocale::c().toInt(tableItem->text(), &item.ok);
        else if (typeid(T) == typeid(numeric::fixed))
        {
            item.ok = true;
            try
            {
                item.value = numeric::fixed(tableItem->text().trimmed().toStdString());
            }
            catch(...)
            {
                item.ok = false;
            }
        }
        else
            item.value = QLocale::c().toFloat(tableItem->text(), &item.ok);
        item.item = tableItem;
        if (item.ok)
            item.ok = (item.value >= 0);
        items->push_back(item);
    }
    return items;
}

void MainWindow::openSettingsWindow()
{
    activationUiFeature_.ShowSettingsWindow(appSettings_.get(), this, [this]() { applySignalStatsSettings(); });
}

app::features::PortLifecycleFeature::Context MainWindow::makePortLifecycleContext(bool startRequested)
{
    app::features::PortLifecycleFeature::Context context{};
    context.startRequested = startRequested;
    context.portName = appSettings_->PortName;
    context.legacyProtocolEnabled = appSettings_->LegacyProtocolEnabled;
    context.settingsTabIndex = Tabs::settingsTab;
    context.defaultSettingsAddress = settingsAddressCurrent_;
    context.defaultPollDeviceCount = pollDeviceCountCurrent_;
    context.defaultPollBaseAddress = pollBaseAddressCurrent_;
    context.autoReconnectIntervalTicks = kAutoReconnectIntervalTicks;
    context.actionStart = ui_->actionStart;
    context.actionResetDevices = ui_->actionResetDevices;
    context.actionSettings = ui_->actionSettings;
    context.actionLicenseKey = ui_->actionLicenseKey;
    context.tabWidget = ui_->tabWidget;
    context.workToolbarContainer = ui_->workToolbarContainer;
    context.calibrationToolbarContainer = ui_->calibrationToolbarContainer;
    context.deviceSessionManager = &deviceSessionManager_;
    context.operationQueue = &operationQueue_;
    context.workflow = &workflow_;
    context.pollCadenceController = &pollingOrchestrator_.Cadence();
    context.pollingSignalFeature = &pollingOrchestrator_.Signals();
    context.pollingStatusFeature = &pollingOrchestrator_.Status();
    context.pollingVisualsFeature = &pollingOrchestrator_.Visuals();
    context.pollDriverFeature = &pollDriverFeature_;
    context.resetRangeWriteBatchState = [this]() { operationOrchestrator_.ResetRangeWriteBatchState(workflow_); };
    context.statusBarCoordinator = &statusBarCoordinator_;
    context.settingsAddressCurrent = &settingsAddressCurrent_;
    context.pollDeviceCountCurrent = &pollDeviceCountCurrent_;
    context.pollBaseAddressCurrent = &pollBaseAddressCurrent_;
    context.applySignalStatsSettings = [this]() { applySignalStatsSettings(); };
    context.refreshSignalCellsForCurrentRange = [this]() { refreshSignalCellsForCurrentRange(); };
    context.refreshAddressControlPanel = [this]() { updateAddressControlPanel(); };
    context.refreshActionButtonsState = [this]() { refreshActionButtonsState(); };
    context.releaseExclusiveWriteWindow = [this]() { releaseExclusiveWriteWindow(); };
    context.showOpenPortError = [this](const QString& text) {
        QMessageBox::critical(this, nullptr, text, QMessageBox::Ok);
    };
    return context;
}

void MainWindow::togglePortConnection()
{
    portLifecycleFeature_.HandleStartStop(makePortLifecycleContext(ui_->actionStart->isChecked()));
}

void MainWindow::tryAutoReconnectPort()
{
    portLifecycleFeature_.TryAutoReconnect(makePortLifecycleContext(ui_->actionStart->isChecked()));
}

void MainWindow::timerOverflow()
{
    const int sessionIndex = kDedicatedDeviceSessionIndex;
    if (sessionIndex < 0 || sessionIndex >= deviceSessionManager_.SessionCount())
        return;

    const bool portOpen = deviceSessionManager_.IsPortOpen();
    const int tabIndex = ui_->tabWidget->currentIndex();

    pollDriverFeature_.Tick({
        deviceSessionManager_.Backend(),
        pollTimer_,
        kDeviceSessionCount,
        tabIndex,
        Tabs::settingsTab,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        kBroadcastResetPollHoldMs,
        [this]() { tryAutoReconnectPort(); },
        [this, portOpen, tabIndex, sessionIndex]() {
            app::presentation::polling::PollEngineController::SettingsContext settingsContext{
                portOpen,
                tabIndex == Tabs::settingsTab,
                sessionIndex,
                settingsAddressCurrent_,
                workflow_,
                operationQueue_,
                operationQueuePresenter_,
                [this](int targetIndex) { return ensureExclusiveWriteWindow(targetIndex); },
                [this]() { releaseExclusiveWriteWindow(); },
                [this](int targetSessionIndex, int targetAddr) {
                    if (targetSessionIndex < 0 || targetSessionIndex >= deviceSessionManager_.SessionCount())
                        return;

                    app::presentation::settings::SettingsPresenter::Context context{
                        deviceSessionManager_.SessionAt(targetSessionIndex),
                        workflow_,
                        pendingPrimarySettings_,
                        pendingTempCompSettings_,
                        shouldWriteTempCompAfterPrimary_,
                        targetSessionIndex,
                        targetAddr,
                        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
                        [this]() { pollingOrchestrator_.Status().SetResponseOk(); },
                        [this]() { pollingOrchestrator_.Status().SetResponseNoReply(); },
                        [this]() { pollingOrchestrator_.Status().SetResponseNA(); },
                        [this]() { pollingOrchestrator_.Status().PulseTx(); },
                        {},
                        [](int) {},
                        [this](const QString& text) { statusBarCoordinator_.SetQuery(text); }
                    };
                    primarySettingsOrchestrator_.Presenter().Tick(context);
                },
                [this]() { refreshActionButtonsState(); }
            };
            if (primarySettingsTab_ == nullptr || !primarySettingsTab_->ReadInProgress())
                pollingOrchestrator_.Engine().TickSettings(settingsContext);
        },
        [this, portOpen]() {
            app::presentation::polling::PollEngineController::RangeContext rangeContext{
                portOpen,
                false,
                workflow_,
                operationQueue_,
                operationQueuePresenter_,
                pollingOrchestrator_.Cadence(),
                []() {},
                []() {},
                [this]() { refreshActionButtonsState(); }
            };
            pollingOrchestrator_.Engine().TickRange(rangeContext);
        },
        [this, portOpen, tabIndex]() {
            const int activeDeviceCount = activePollDeviceCount();
            const int activeMaxIndex = activeDeviceCount - 1;
            workflow_.normalizePollIndex(activeMaxIndex);
            const int addr = pollBaseAddressCurrent_;
            auto* table = tabIndex == Tabs::workModeTab ? ui_->workModeTableWidget : ui_->calibrationTableWidget;

            app::presentation::polling::PollEngineController::RangeContext rangeContext{
                portOpen,
                true,
                workflow_,
                operationQueue_,
                operationQueuePresenter_,
                pollingOrchestrator_.Cadence(),
                [this, tabIndex, addr, table, activeDeviceCount, activeMaxIndex]() {
                    pollingOrchestrator_.Signals().ResetForNonPolledAddrs(addr, activeDeviceCount, excludedRows_);
                    app::presentation::polling::PollPresenter::Context context{
                        workflow_,
                        pollingOrchestrator_.Cadence(),
                        excludedRows_,
                        activeDeviceCount,
                        activeMaxIndex,
                        addr,
                        appSettings_ != nullptr ? appSettings_->LegacyProtocolEnabled : true,
                        [this](int index) { return sessionStateAt(index); },
                        [this, addr](int index) { sessionConnectAt(index, addr + index); },
                        [this](int index) { sessionRequestDataAt(index); },
                        [this](int index) { return sessionResultAt(index); },
                        [this](int index) { return sessionCapabilitiesAt(index); },
                        [this](int index) { return sessionIsDeprecatedProtocolAt(index); },
                        [this]() { refreshActionButtonsState(); },
                        [this]() {
                            pollingOrchestrator_.Status().SetPollingIdle(
                                statusBarCoordinator_,
                                trMain("Опрос: ожидание"));
                            pollingOrchestrator_.Status().SetResponseNA();
                        },
                        [this](int index) {
                            return pollingOrchestrator_.Visuals().CurrentState(
                                       index,
                                       excludedRows_,
                                       [this](int row) {
                                           return row >= 0 &&
                                                  row < deviceSessionManager_.SessionCount() &&
                                                  deviceSessionManager_.SessionAt(row).GetState().Connected;
                                       },
                                       [this](int row) {
                                           return row >= 0 &&
                                                  row < deviceSessionManager_.SessionCount() &&
                                                  deviceSessionManager_.SessionAt(row).IsDeprecatedProtocol();
                                       })
                                .stale;
                        },
                        [this, addr, activeDeviceCount](int index) {
                            return pollingOrchestrator_.Signals().ShouldDeferInRange(
                                addr + index,
                                addr,
                                activeDeviceCount,
                                excludedRows_);
                        },
                        [this, addr](int index) { pollingOrchestrator_.Signals().ConsumeDeferred(addr + index); },
                        [this, table, addr](int index) {
                            pollingOrchestrator_.Signals().OnScheduled(addr + index);
                            redrawPollingRows(table);
                        },
                        [this](int absoluteAddr) {
                            pollingOrchestrator_.Status().SetPollingExchangePending(
                                statusBarCoordinator_,
                                absoluteAddr,
                                "connect");
                        },
                        [this](int absoluteAddr) {
                            pollingOrchestrator_.Signals().RecordRequestIssued(absoluteAddr);
                            pollingOrchestrator_.Status().SetPollingExchangePending(
                                statusBarCoordinator_,
                                absoluteAddr,
                                "request");
                        },
                        [this, tabIndex, addr, table](int index,
                                                      const protocol::model::SgitemData& data,
                                                      const device::DeviceCapabilities& caps,
                                                      bool deprecated) {
                            const QString protocolName =
                                (index >= 0 && index < deviceSessionManager_.SessionCount())
                                    ? deviceSessionManager_.SessionAt(index).ProtocolName()
                                    : QStringLiteral("UNKNOWN");
                            pollingResponseOrchestrator_->HandleSuccess({
                                tabIndex,
                                Tabs::workModeTab,
                                Tabs::calibrationTab,
                                addr,
                                index,
                                activePollDeviceCount(),
                                activate_.HasAccess(app::core::access_keys::kTempComp),
                                isTempCompTableValid_,
                                deprecated,
                                deviceSessionManager_.IsPortOpen(),
                                this,
                                table,
                                ui_->workModeTableWidget,
                                ui_->calibrationTableWidget,
                                protocolName,
                                data,
                                caps,
                                &excludedRows_,
                                &statusBarCoordinator_,
                                [this](int targetAbsoluteAddr, int row, bool noReply, bool deprecatedProtocol) {
                                    cachePollingRowState(targetAbsoluteAddr, row, noReply, deprecatedProtocol);
                                }
                            });
                        },
                        [this, addr, table](int index) {
                            pollingResponseOrchestrator_->HandleNoReply({
                                addr,
                                index,
                                activePollDeviceCount(),
                                table,
                                ui_->workModeTableWidget,
                                ui_->calibrationTableWidget,
                                &excludedRows_,
                                &statusBarCoordinator_,
                                [this](int targetAbsoluteAddr, int row, bool noReply, bool deprecatedProtocol) {
                                    cachePollingRowState(targetAbsoluteAddr, row, noReply, deprecatedProtocol);
                                }
                            });
                        },
                        [this, addr, table](int index) {
                            pollingResponseOrchestrator_->HandleNoReply({
                                addr,
                                index,
                                activePollDeviceCount(),
                                table,
                                ui_->workModeTableWidget,
                                ui_->calibrationTableWidget,
                                &excludedRows_,
                                &statusBarCoordinator_,
                                [this](int targetAbsoluteAddr, int row, bool noReply, bool deprecatedProtocol) {
                                    cachePollingRowState(targetAbsoluteAddr, row, noReply, deprecatedProtocol);
                                }
                            });
                        },
                        [this, tabIndex](int) {
                            pollingResponseOrchestrator_->HandleAfterResponse({
                                tabIndex == Tabs::calibrationTab,
                                [this]() { refreshCalibrationSelection(); }
                            });
                        }
                    };
                    pollingOrchestrator_.Presenter().Tick(context);
                },
                [this, addr]() { tickRangeWriteOperation(addr); },
                [this]() { refreshActionButtonsState(); }
            };
            pollingOrchestrator_.Engine().TickRange(rangeContext);
        },
        [this]() { refreshActionButtonsState(); },
        [this]() {
            const qint64 tooltipNowMs = QDateTime::currentMSecsSinceEpoch();
            if (!pollingOrchestrator_.Signals().ConsumeTooltipRefreshDue(
                    tooltipNowMs,
                    kSignalTooltipRefreshIntervalMs))
                return;

            pollingOrchestrator_.Signals().RefreshTooltipsForCurrentRange(
                pollBaseAddressCurrent_,
                activePollDeviceCount(),
                excludedRows_);
            pollingOrchestrator_.Signals().RefreshVisibleTooltipAtCursor(
                pollBaseAddressCurrent_,
                activePollDeviceCount(),
                excludedRows_);
        },
        [this]() {
            pollingOrchestrator_.Signals().ResetScheduling();
            workflow_.state.connectProbeBudget = 0;
            workflow_.state.transientNoReplyBudget = 0;
            pollingOrchestrator_.Signals().ResetStats();
            emitDataSentForCurrentOperation(trMain("Широковещательный сброс всех датчиков"), true);
            emitEndDataSendingForCurrentOperation();
        }
    });
}

void MainWindow::openAboutWindow()
{
    activationUiFeature_.ShowAboutWindow(this);
}

void MainWindow::openActivationWindow()
{
    activationUiFeature_.ShowActivationWindow(activate_, this);
}

app::features::AppShutdownFeature::Context MainWindow::makeAppShutdownContext()
{
    app::features::AppShutdownFeature::Context context{};
    context.pollTimer = pollTimer_;
    context.pollingStatusFeature = &pollingOrchestrator_.Status();
    context.operationQueue = &operationQueue_;
    context.closeDeviceWindows = [this]() { pollingOrchestrator_.Tabs().CloseAllWindows(); };
    context.deviceSessionManager = &deviceSessionManager_;
    return context;
}

MainWindow::~MainWindow()
{
    delete ui_;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    {
        QSettings settings(QString::fromLatin1(kMainWindowSettingsFile), QSettings::IniFormat);
        settings.beginGroup(QString::fromLatin1(kMainWindowSettingsGroup));
        settings.setValue(QString::fromLatin1(kMainWindowHeightKey), height());
        settings.setValue(QString::fromLatin1(kMainWindowPosKey), pos());
        settings.endGroup();
        settings.sync();
    }

    appShutdownFeature_.Shutdown(makeAppShutdownContext());

    QMainWindow::closeEvent(event);
}
} // namespace app::ui



























