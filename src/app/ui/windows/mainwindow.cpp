#include "app/ui/windows/mainwindow.h"
#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/core/settings.h"
#include "app/ui/theme.h"
#include "app/ui/windowchrome.h"
#include "app/ui/windows/aboutwindow.h"
#include "app/ui/windows/activatewindow.h"
#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/windows/loadingwindow.h"
#include "app/ui/windows/progresswindow.h"
#include "app/ui/windows/settingswindow.h"
#include "app/ui/trend/trendwindow.h"
#include "device/devicebackend.h"
#include "device/threadeddevicesession.h"
#include "utils/tracelogger.h"
#include "ui_mainwindow.h"
#include "build_version.h"
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>

namespace app::ui{
app::core::Activate& activate = app::core::Activate::Instance();
namespace
{
QString trMain(const char* sourceText)
{
    return QCoreApplication::translate("MainWindow", sourceText);
}

class NoSelectionPaintDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        opt.state &= ~QStyle::State_Selected;
        opt.state &= ~QStyle::State_HasFocus;
        QStyledItemDelegate::paint(painter, opt, index);
    }
};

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

constexpr int kWorkDeviceCount = 16;
constexpr int kCalibrationDeviceCount = 16;
constexpr int kDedicatedDeviceSessionIndex = kWorkDeviceCount;
constexpr int kDeviceSessionCount = kDedicatedDeviceSessionIndex + 1;
constexpr int kSettingsTimerIntervalMs = 15;
constexpr int kPollDriverTickMs = 15;
constexpr int kAutoReconnectIntervalTicks = 67;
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
constexpr qint64 kPollingTabEntryIdleWaitMs = 300;
} // namespace

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    primarySettingsTab_ = std::make_unique<app::ui::tabs::PrimarySettingsTab>(ui);
    calibrationTab_ = std::make_unique<app::ui::tabs::CalibrationTab>(ui);
    workModeTab_ = std::make_unique<app::ui::tabs::WorkModeTab>(ui);
    lastTabIndex = ui->tabWidget->currentIndex();
    windowchrome::applyNoMaximizeButtons(this, true);

    deviceBackend = std::make_unique<device::DeviceBackend>();
    for (int i = 0; i < kDeviceSessionCount; i++)
        sgitemArr.push_back(std::make_unique<device::ThreadedDeviceSession>(*deviceBackend, i));
    pollingVisualsFeature.Initialize(kWorkDeviceCount);
    pollingSignalFeature.ResetScheduling();

    pollTimer = new QTimer(this);
    pollTimer->start(kPollDriverTickMs);
    pollCadenceController.Reset();

    auto configurePollingTableBasics = [](QTableWidget* table) {
        if (table == nullptr)
            return;
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->horizontalHeader()->setStretchLastSection(false);
    };
    configurePollingTableBasics(ui->workModeTableWidget);
    configurePollingTableBasics(ui->calibrationTableWidget);
    ui->methaneTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->methaneTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);

    if (ui->calibrationTableWidget->columnCount() < 7)
    {
        ui->calibrationTableWidget->setColumnCount(7);
        ui->calibrationTableWidget->setHorizontalHeaderLabels(
            QStringList() << trMain("Тип") << trMain("Заводской N") << trMain("Напряжение") << trMain("Концентрация") << trMain("Темп.") << trMain("Пороги") << trMain("Связь"));
    }

    pollingSignalFeature.Setup({
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        kSignalColumnWork,
        kSignalColumnCalibration,
        kSignalColumnWidthPx
    });
    pollingSignalFeature.EnsureColumns(trMain("Связь"));

    auto ensureDeviceTableShape = [](QTableWidget* table, int rowCount) {
        if (table == nullptr)
            return;

        const int columnCount = table->columnCount();
        table->setRowCount(rowCount);
        for (int row = 0; row < rowCount; ++row)
        {
            if (table->verticalHeaderItem(row) == nullptr)
                table->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
            for (int col = 0; col < columnCount; ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };
    ensureDeviceTableShape(ui->workModeTableWidget, kWorkDeviceCount);
    ensureDeviceTableShape(ui->calibrationTableWidget, kCalibrationDeviceCount);

    const std::array<QTableWidget*, 4> tables = {
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        ui->methaneTableWidget,
        ui->carbonMonoxideTableWidget
    };
    for (auto* table : tables)
    {
        table->setAlternatingRowColors(true);
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    }
    applyTableTypography();
    auto alignColumnCenter = [](QTableWidget* table, int column) {
        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, column);
            if (item != nullptr)
                item->setTextAlignment(Qt::AlignCenter);
        }
    };
    const std::array<int, 7> workColumns = {0, 1, 2, 3, 4, 5, 6};
    for (int column : workColumns)
        alignColumnCenter(ui->workModeTableWidget, column);
    const std::array<int, 6> calibrationColumns = {0, 1, 2, 3, 4, 5};
    for (int column : calibrationColumns)
        alignColumnCenter(ui->calibrationTableWidget, column);

    const QString noSelectionVisual =
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }";
    ui->workModeTableWidget->setStyleSheet(noSelectionVisual);
    ui->calibrationTableWidget->setStyleSheet(noSelectionVisual);
    ui->calibrationTableWidget->setItemDelegate(new NoSelectionPaintDelegate(ui->calibrationTableWidget));

    connect(pollTimer, SIGNAL(timeout()), SLOT(timerOverflow()));

    connect(ui->actionAbout, SIGNAL(triggered()), SLOT(aboutButton()));
    connect(ui->actionResetDevices, SIGNAL(triggered()), SLOT(resetAllDevicesButton()));
    connect(ui->actionSettings, SIGNAL(triggered()), SLOT(settingsButton()));
    connect(ui->actionStart, SIGNAL(triggered()), SLOT(startButton()));
    connect(ui->actionLicenseKey, SIGNAL(triggered()), SLOT(licenseButton()));
    connect(ui->carbonMonoxideTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyCalibrationTab()));
    connect(ui->methaneTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyCalibrationTab()));
    connect(ui->defaultLifeButton, SIGNAL(clicked()), SLOT(defaultButton()));
    connect(ui->setGasMix1RadioButton, SIGNAL(clicked()), SLOT(gasMixRadioButtons()));
    connect(ui->setGasMix2RadioButton, SIGNAL(clicked()), SLOT(gasMixRadioButtons()));
    connect(ui->setGasMix3RadioButton, SIGNAL(clicked()), SLOT(gasMixRadioButtons()));
    connect(ui->readSettingsButton, SIGNAL(clicked()), SLOT(readSettingsButton()));
    connect(ui->writeSettingsButton, SIGNAL(clicked()), SLOT(writeButton()));
    connect(ui->tabWidget, SIGNAL(currentChanged(int)), SLOT(tabChanged(int)));
    connect(ui->tempCorrButton, SIGNAL(clicked()), SLOT(tempCorrButton()));

    connect(ui->calibrateSelectedButton,  SIGNAL(clicked()), SLOT(calibrateAll()));

    const QString pollHeaderHint =
        trMain("Клик: включить/исключить строку из опроса. Протяжка ЛКМ: исключить диапазон. Протяжка ПКМ: включить диапазон.");
    auto bindPollingTableSignals = [this, &pollHeaderHint](QTableWidget* table, const char* contextMenuSlot) {
        table->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(table, SIGNAL(customContextMenuRequested(QPoint)), this, contextMenuSlot);
        connect(table->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollRow(int)));
        table->verticalHeader()->viewport()->installEventFilter(this);
        table->verticalHeader()->setToolTip(pollHeaderHint);
        connect(table, SIGNAL(cellDoubleClicked(int,int)), SLOT(workOrCalibTableDoubleClicked(int,int)));
        connect(table->horizontalHeader(),
                &QHeaderView::sectionDoubleClicked,
                this,
                [this](int) { toggleHideExcludedRowsInTables(); });
    };
    bindPollingTableSignals(ui->workModeTableWidget, SLOT(workTableMenu(QPoint)));
    bindPollingTableSignals(ui->calibrationTableWidget, SLOT(calibrationTableMenu(QPoint)));

    const QString hideExcludedHint =
        trMain("Двойной клик по заголовку: скрыть/показать неопросные строки.");
    ui->workModeTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);
    ui->calibrationTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);

    settTab = ui->tabWidget->widget(0);
    workTab = ui->tabWidget->widget(1);
    calibTab = ui->tabWidget->widget(2);

    activate.ActivateKeyFile();
    registered();

    initUI();
    readSettingsFile();
    applySignalStatsSettings();
    initHotkeys();
    ui->calibrateSelectedButton->setText(trMain("Градуировать"));
    ui->calibrateSelectedButton->setToolTip(trMain("Градуировать датчики текущим ПГС"));
    ui->calibrateSelectedButton->setStyleSheet(QString());
    ui->calibrateSelectedButton->setProperty("gas_enabled", false);
    ui->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // By default all active rows are included in polling.
    connect(ui->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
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
    typeGasDetector();
    verifyTempCompTab();
}


void MainWindow::registered()
{
    ui->tabWidget->blockSignals(true);
    ui->tabWidget->clear();
    ui->tabWidget->insertTab(Tabs::workModeTab, workTab, trMain("Рабочий режим"));
    ui->tabWidget->insertTab(Tabs::settingsTab, settTab, trMain("Первичные настройки"));
    ui->tabWidget->insertTab(Tabs::calibrationTab,
                            activate.HasAccess(app::core::access_keys::kCalibration) ? calibTab : new QWidget(), trMain("Градуировка"));
    ui->tabWidget->setTabEnabled(Tabs::calibrationTab, activate.HasAccess(app::core::access_keys::kCalibration));

    const bool registeredUser = activate.IsRegistered();
    ui->lifeCounterSpinBox->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->lifeCounterLabel->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->defaultLifeButton->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->resetCheckBox->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kCalibration) && activate.HasAccess(app::core::access_keys::kTempComp));


    ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
    ui->tabWidget->blockSignals(false);

    if (primarySettingsTab_ != nullptr)
    {
        syncPrimarySettingsUnifiedFromLegacy();
        verifyTempCompTab();
        settingsTabChanged();
    }
}

void MainWindow::workTableMenu(QPoint pos)
{
    if (workModeTab_ == nullptr)
        return;

    QTableWidget* table = workModeTab_->Table();
    const auto row = workModeTab_->ResolveContextMenuRow(pos, static_cast<int>(sgitemArr.size()));
    if (!row.has_value())
        return;

    pollingTabsFeature.ShowWorkContextMenu({
        &workMenuController,
        &deviceWindowsFeature,
        *row,
        pollBaseAddressCurrent,
        kWorkDeviceCount,
        table,
        pos,
        this,
        activate.HasAccess(app::core::access_keys::kTempComp),
        activate.HasAccess(app::core::access_keys::kSystemInfo),
        activate.HasAccess(app::core::access_keys::kCalibration),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int index) { return excluded.contains(index); },
        [this](int index) { return sgitemArr.at(index)->GetState().Connected; },
        [this](int index) -> std::optional<uint> {
            auto data = sgitemArr.at(index)->Result();
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int index) { return sgitemArr.at(index)->Capabilities(); },
        [this](int index) { return sgitemArr.at(index)->ProtocolName(); },
        [this](int targetRow) {
            pollingTabsFeature.OpenTrendWindowForRow({
                &deviceWindowsFeature,
                targetRow,
                kWorkDeviceCount,
                pollBaseAddressCurrent,
                [this](int index) { return sgitemArr.at(index)->Result(); }
            });
        },
        [this](int requestedAbsoluteAddr,
               app::ui::systeminfo::SystemInfoWindow::ContextAction action,
               QWidget* dialogParent) {
            handleSystemInfoContextAction(requestedAbsoluteAddr, action, dialogParent);
        },
        [this](uint addr) { resetDeviceMenu(addr); }
    });
}

void MainWindow::calibrationTableMenu(QPoint pos)
{
    if (calibrationTab_ == nullptr)
        return;

    QTableWidget* table = calibrationTab_->Table();
    const auto row = calibrationTab_->ResolveContextMenuRow(pos, static_cast<int>(sgitemArr.size()));
    if (!row.has_value())
        return;

    pollingTabsFeature.ShowCalibrationContextMenu({
        &calibrationMenuController,
        &deviceWindowsFeature,
        *row,
        pollBaseAddressCurrent,
        kWorkDeviceCount,
        currentGasMix,
        GasMixTable::GasMix2,
        GasMixTable::GasMix3,
        FLAG_CO_TYPE,
        table,
        pos,
        this,
        activate.HasAccess(app::core::access_keys::kSystemInfo),
        activate.HasAccess(app::core::access_keys::kCalibration),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int index) { return excluded.contains(index); },
        [this](int index) { return sgitemArr.at(index)->GetState().Connected; },
        [this](int index) -> std::optional<uint> {
            auto data = sgitemArr.at(index)->Result();
            if (data == nullptr)
                return std::nullopt;
            return data->Snum;
        },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int index) { return sgitemArr.at(index)->Capabilities(); },
        [this](int index) { return sgitemArr.at(index)->ProtocolName(); },
        [this](int index) -> std::optional<int> {
            auto data = sgitemArr.at(index)->Result();
            if (data == nullptr)
                return std::nullopt;
            return static_cast<int>(data->Type.SensorType);
        },
        [this, targetRow = *row]() {
            if (targetRow < 0 || targetRow >= activePollDeviceCount() || targetRow >= static_cast<int>(sgitemArr.size()))
                return;
            if (!isCalibrationEligibleRow(targetRow))
                return;
            const int operationId = allocateUiOperationId();
            workflow.resetWriteCalibState();
            enqueueOperation(app::workflow::Mode::WriteCalib, static_cast<uint32_t>(targetRow), operationId);
            auto* loading = new LoadingWindow(operationId, this);
            loading->show();
        },
        [this](int requestedAbsoluteAddr,
               app::ui::systeminfo::SystemInfoWindow::ContextAction action,
               QWidget* dialogParent) {
            handleSystemInfoContextAction(requestedAbsoluteAddr, action, dialogParent);
        },
        [this](uint absoluteAddr) { resetCalibrationMenu(absoluteAddr); },
        [this](uint addr) { resetDeviceMenu(addr); }
    });
}

void MainWindow::initUI()
{
    ui->tabWidget->setVisible(false);
    ui->actionResetDevices->setVisible(false);

    ui->toolBar->toggleViewAction()->setEnabled(false);
    const int toolbarIconExtent =
        style()->pixelMetric(QStyle::PM_ToolBarIconSize, nullptr, ui->toolBar);
    ui->toolBar->setIconSize(QSize(toolbarIconExtent, toolbarIconExtent));
    ui->statusBar->setSizeGripEnabled(false);
    const QString debugSuffix =
#ifdef QT_DEBUG
        " [Debug]";
#else
        "";
#endif
    this->setWindowTitle(QString(trMain("Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]%5"))
                         .arg(VERSION_MAJOR)
                         .arg(VERSION_MINOR)
                         .arg(VERSION_MICRO)
                         .arg(VERSION_BUILD)
                         .arg(debugSuffix));

    pollingStatusFeature.Setup({
        ui->statusBar,
        this,
        kStatusIoBlinkIntervalMs,
        kStatusIoActivityWindowMs,
        kStatusIndicatorLedSizePx,
        kStatusIndicatorWidthPx,
        kStatusIndicatorOffGray
    });
    pollingStatusFeature.Bind({&statusBarCoordinator});
    pollingStatusFeature.SetResponseNA();

    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    if (ui->calibrationTableWidget->columnCount() >= 6)
    {
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    }
    setupWorkModeTabLayout();
    setupPrimarySettingsTabLayout();
    setupCalibrationTabLayout();
    setupAddressControlPanel();
    const QSize fixedMainSize(900, 640);
    resize(fixedMainSize);
    setMinimumSize(fixedMainSize);
    setMaximumSize(fixedMainSize);
}

void MainWindow::setupAddressControlPanel()
{
    addressControlPanel.Setup(ui->tabWidget,
                              {
                                  [this](int value) {
                                      settingsAddressCurrent = value;
                                      addrSpinChanged2(value);
                                  },
                                  [this](int value) {
                                      const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
                                      pollDeviceCountCurrent = std::clamp(value, 1, maxCount);
                                      const int maxBase = std::max(1, 247 - (pollDeviceCountCurrent - 1));
                                      if (pollBaseAddressCurrent > maxBase)
                                          pollBaseAddressCurrent = maxBase;
                                      for (auto& sgitem : sgitemArr)
                                          sgitem->Disconnect();
                                      applyPolledDeviceCountToTables();
                                      deviceWindowsFeature.SyncSystemInfoPermissions({
                                          activate.HasAccess(app::core::access_keys::kCalibration),
                                          activate.HasAccess(app::core::access_keys::kLifeCounter),
                                          activate.HasAccess(app::core::access_keys::kLifeCounter),
                                          [this](int absoluteAddr) { return isAbsoluteAddrInActivePollRange(absoluteAddr); }
                                      });
                                      refreshAddressControlPanel();
                                  },
                                  [this]() {
                                      const int activeCount = activePollDeviceCount();
                                      const int minBase = 1;
                                      const int maxBase = std::max(1, 247 - (activeCount - 1));
                                      pollBaseAddressCurrent =
                                          std::clamp(pollBaseAddressCurrent - 1, minBase, maxBase);
                                      addrSpinChanged(pollBaseAddressCurrent);
                                  },
                                  [this]() {
                                      const int activeCount = activePollDeviceCount();
                                      const int minBase = 1;
                                      const int maxBase = std::max(1, 247 - (activeCount - 1));
                                      pollBaseAddressCurrent =
                                          std::clamp(pollBaseAddressCurrent + 1, minBase, maxBase);
                                      addrSpinChanged(pollBaseAddressCurrent);
                                  }
                              });
    refreshAddressControlPanel();
}

int MainWindow::activePollDeviceCount() const
{
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    return std::clamp(pollDeviceCountCurrent, 1, maxCount);
}

void MainWindow::applyPolledDeviceCountToTables()
{
    const int count = activePollDeviceCount();
    pollDeviceCountCurrent = count;

    for (int row = 0; row < kWorkDeviceCount; ++row)
    {
        const bool active = row < count;
        if (!active && !excluded.contains(row))
            excluded.append(row);

        if (row >= count)
            pollingVisualsFeature.SetNoReply(row, false);
    }

    applyPollingRowVisibility();
    resetTableVHeader(ui->workModeTableWidget);
    resetTableVHeader(ui->calibrationTableWidget);
    refreshSignalCellsForCurrentRange();
    redrawAllPollingTables();
    syncExcludedRowInteractivity();
}

void MainWindow::applyPollingRowVisibility()
{
    pollingVisualsFeature.ApplyRowVisibility(
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        activePollDeviceCount(),
        excluded);
}

void MainWindow::toggleHideExcludedRowsInTables()
{
    const bool hidden = pollingVisualsFeature.ToggleHideExcludedRows();
    applyPollingRowVisibility();

    statusBarCoordinator.SetQuery(
        hidden
            ? trMain("Неопросные строки скрыты")
            : trMain("Неопросные строки показаны"));
}

void MainWindow::refreshAddressControlPanel()
{
    const int tabIndex = ui->tabWidget->currentIndex();
    const int activeCount = activePollDeviceCount();
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    const int maxBase = std::max(1, 247 - (activeCount - 1));
    pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent, 1, maxBase);
    const int pollEnd = pollBaseAddressCurrent + activeCount - 1;
    addressControlPanel.Refresh({
        tabIndex,
        Tabs::settingsTab,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        settingsAddressCurrent,
        activeCount,
        maxCount,
        pollBaseAddressCurrent,
        pollEnd,
        pollBaseAddressCurrent > 1,
        pollBaseAddressCurrent < maxBase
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
            [this]() { settingsTabChanged(); },
            [this]() { typeGasDetector(); },
            [this]() {
                verifyTempCompTab();
                settingsTabChanged();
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

app::presentation::settings::SettingsReadPresenter::Context
MainWindow::makePrimarySettingsReadContext(bool disableTempComp) const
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
    context.hasValveCombo = (primarySettingsTab_ != nullptr && primarySettingsTab_->ValveModeCombo() != nullptr);
    context.hasClassCombo = (primarySettingsTab_ != nullptr && primarySettingsTab_->DeviceClassCombo() != nullptr);
    context.hasSensorCombo = (primarySettingsTab_ != nullptr && primarySettingsTab_->SensorTypeCombo() != nullptr);
    context.disableTempComp = disableTempComp;
    return context;
}

app::presentation::settings::SettingsWritePresenter::Context
MainWindow::makePrimarySettingsWriteContext(const std::function<QString(int)>& textAtRow) const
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
    context.resetRequested = ui->resetCheckBox->isChecked();
    context.methaneSelected = sensorTypeFromCombo(primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->SensorTypeCombo()) == UiSensorType::CH4;
    context.tempCompTableOk = tempCompTableOk;
    context.lifeCounterValue = ui->lifeCounterSpinBox->value();
    context.valveValue = toProtocolValve(valveModeFromCombo(primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->ValveModeCombo()));
    context.sensorTypeValue = toProtocolSensorType(sensorTypeFromCombo(primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->SensorTypeCombo()));
    context.deviceClassValue = toProtocolDeviceClass(deviceClassFromCombo(primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->DeviceClassCombo()));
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
MainWindow::makePrimarySettingsValidationContext(
    const std::function<QString(int)>& textAtRow,
    const std::function<void(int, const QColor&)>& setRowColor) const
{
    const auto* valveCombo = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->ValveModeCombo();
    const auto* classCombo = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->DeviceClassCombo();
    const auto* sensorCombo = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->SensorTypeCombo();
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
    context.normalColor = ::ui::theme::kNormal;
    context.errorColor = ::ui::theme::kError;
    context.textAtRow = textAtRow;
    context.setRowColor = setRowColor;
    return context;
}

void MainWindow::applyPrimarySettingsReadResult(
    const app::presentation::settings::SettingsReadPresenter::Result& result)
{
    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->ApplyReadResult(result);
}

void MainWindow::syncPrimarySettingsUnifiedFromLegacy()
{
    if (primarySettingsTab_ == nullptr)
        return;

    primarySettingsTab_->SyncUnifiedFromLegacy({
        activate.IsRegistered(),
        activate.HasAccess(app::core::access_keys::kSerialNumber),
        activate.HasAccess(app::core::access_keys::kThresholds),
        activate.HasAccess(app::core::access_keys::kTempThresholds),
        activate.HasAccess(app::core::access_keys::kTempComp),
        activate.HasAccess(app::core::access_keys::kDeviceClass),
        activate.HasAccess(app::core::access_keys::kSensorType)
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
    currentGasMixLabel = calibrationTab_->CurrentGasMixLabel();
    updateCurrentGasMixLabel(currentGasMix);
}

void MainWindow::applyTableTypography()
{
    const std::array<QTableWidget*, 4> tables = {
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        ui->methaneTableWidget,
        ui->carbonMonoxideTableWidget
    };

    for (auto* table : tables)
    {
        if (table == nullptr)
            continue;

        QFont font = table->font();
        if (table == ui->workModeTableWidget || table == ui->calibrationTableWidget)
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

    normalizeDeviceTableVisuals(ui->workModeTableWidget);
    normalizeDeviceTableVisuals(ui->calibrationTableWidget);
}

void MainWindow::syncExcludedRowInteractivity()
{
    const int activeCount = activePollDeviceCount();
    auto* sel = ui->calibrationTableWidget->selectionModel();
    if (sel != nullptr)
    {
        for (int row = 0; row < ui->calibrationTableWidget->rowCount(); ++row)
        {
            if (row >= activeCount || excluded.contains(row))
                sel->select(ui->calibrationTableWidget->model()->index(row, 0),
                            QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
        }
    }

    for (int row = 0; row < ui->calibrationTableWidget->rowCount(); ++row)
    {
        const bool selectable = row < activeCount && !excluded.contains(row);

        for (int col = 0; col < ui->calibrationTableWidget->columnCount(); ++col)
        {
            auto* item = ui->calibrationTableWidget->item(row, col);
            if (item == nullptr)
                continue;
            Qt::ItemFlags flags = item->flags();
            if (selectable)
                flags |= Qt::ItemIsSelectable;
            else
                flags &= ~Qt::ItemIsSelectable;
            item->setFlags(flags);
        }

    }

    updateCalibrateSelectedActionState();
}

void MainWindow::setRowExcluded(int row, bool exclude)
{
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const bool alreadyExcluded = excluded.contains(row);
    if (exclude == alreadyExcluded)
        return;

    pollingVisualsFeature.ClearRowStale(row);

    if (exclude)
    {
        if (!excluded.contains(row))
            excluded.append(row);
        if (row < ui->workModeTableWidget->rowCount())
        {
            pollRowStylePresenter.ClearRow(ui->workModeTableWidget, row);
            pollRowStylePresenter.SetRowColor(ui->workModeTableWidget, row, ::ui::theme::kDisabled);
        }
        if (row < ui->calibrationTableWidget->rowCount())
        {
            pollRowStylePresenter.ClearRow(ui->calibrationTableWidget, row);
            pollRowStylePresenter.SetRowColor(ui->calibrationTableWidget, row, ::ui::theme::kDisabled);
        }
    }
    else
    {
        excluded.removeAll(row);
        pollingVisualsFeature.SetNoReply(row, false);
        const int absoluteAddr = pollBaseAddressCurrent + row;
        pollingSignalFeature.MarkSuccess(absoluteAddr);
        if (row < ui->workModeTableWidget->rowCount())
            pollRowStylePresenter.SetRowColor(ui->workModeTableWidget, row, ::ui::theme::kNormal);
        if (row < ui->calibrationTableWidget->rowCount())
            pollRowStylePresenter.SetRowColor(ui->calibrationTableWidget, row, ::ui::theme::kNormal);
    }

    // If the user excluded the currently processed row, abort pending wait
    // immediately instead of waiting for timeout to expire.
    if (exclude &&
        row == workflow.pollIndex &&
        (workflow.currentMode == app::workflow::Mode::WaitConnect ||
         workflow.currentMode == app::workflow::Mode::WaitResponse))
    {
        workflow.resetWaitConnectState();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        pollCadenceController.CompleteCycle(false);
    }

    const int absoluteAddr = pollBaseAddressCurrent + row;
    pollingSignalFeature.UpdateCellsForRow(row, absoluteAddr, activePollDeviceCount(), excluded);

    applyPollingRowVisibility();
}

bool MainWindow::hasAnyPolledConnectedDevice()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < activeCount && row < static_cast<int>(sgitemArr.size()); ++row)
    {
        if (excluded.contains(row))
            continue;
        if (sgitemArr.at(row)->GetState().Connected)
            return true;
    }
    return false;
}

bool MainWindow::isCalibrationEligibleRow(int row)
{
    const int activeCount = activePollDeviceCount();
    if (row < 0 || row >= activeCount || row >= static_cast<int>(sgitemArr.size()))
        return false;
    if (excluded.contains(row))
        return false;
    if (!sgitemArr.at(row)->GetState().Connected)
        return false;
    if (currentGasMix == GasMixTable::GasMix3 && sgitemArr.at(row)->GetGasType() == FLAG_CO_TYPE)
        return false;
    return true;
}

void MainWindow::refreshActionButtonsState()
{
    const bool hasConnectedPolled = hasAnyPolledConnectedDevice();
    ui->tempCorrButton->setEnabled(hasConnectedPolled);

    int selectedRowsCount = 0;
    int eligibleSelectedCount = 0;
    const auto* selectionModel = ui->calibrationTableWidget->selectionModel();
    if (selectionModel != nullptr)
    {
        const auto rows = selectionModel->selectedRows();
        selectedRowsCount = rows.count();
        for (const QModelIndex& idx : rows)
        {
            if (isCalibrationEligibleRow(idx.row()))
                ++eligibleSelectedCount;
        }
    }

    const bool enabledByGas = ui->calibrateSelectedButton->property("gas_enabled").toBool();
    const int activeCount = activePollDeviceCount();
    int polledEligibleCount = 0;
    for (int row = 0; row < activeCount && row < static_cast<int>(sgitemArr.size()); ++row)
    {
        if (isCalibrationEligibleRow(row))
            ++polledEligibleCount;
    }

    const bool useSelectedRows = selectedRowsCount > 1;
    ui->calibrateSelectedButton->setText(useSelectedRows
                                         ? trMain("Градуировать выбранные")
                                         : trMain("Градуировать опрашиваемые"));

    const int targetCount = useSelectedRows ? eligibleSelectedCount : polledEligibleCount;
    const bool enabled = calibTableOk && enabledByGas && targetCount > 0;
    ui->calibrateSelectedButton->setEnabled(enabled);

    if (!calibTableOk)
        ui->calibrateSelectedButton->setToolTip(trMain("Проверьте значения ПГС в таблицах: есть ошибки ввода."));
    else if (!hasConnectedPolled)
        ui->calibrateSelectedButton->setToolTip(trMain("Нет опрашиваемых датчиков для градуировки."));
    else
    {
        const QString pgs = gasMixLabel(currentGasMix);

        if (useSelectedRows)
            ui->calibrateSelectedButton->setToolTip(trMain("Градуировать выбранные датчики ") + pgs);
        else
            ui->calibrateSelectedButton->setToolTip(trMain("Градуировать опрашиваемые датчики ") + pgs);
    }
}

void MainWindow::updateCalibrateSelectedActionState()
{
    refreshActionButtonsState();
    applyCalibrationSelectionHeaderHighlight();
}

void MainWindow::applyCalibrationSelectionHeaderHighlight()
{
    pollHeaderPresenter.Apply(
        ui->calibrationTableWidget,
        ui->calibrationTableWidget != nullptr ? ui->calibrationTableWidget->selectionModel() : nullptr,
        workflow.pollIndex,
        excluded,
        palette().color(QPalette::WindowText),
        palette().color(QPalette::Base),
        ::ui::theme::kRequest,
        ::ui::theme::kRequest);
}

QString MainWindow::gasMixLabel(int gasMix) const
{
    if (gasMix == GasMixTable::GasMix2)
        return trMain("ПГС 2");
    if (gasMix == GasMixTable::GasMix3)
        return trMain("ПГС 3");
    return trMain("ПГС 1");
}

domain::DeviceState MainWindow::sessionStateAt(int index)
{
    return sgitemArr.at(index)->GetState();
}

void MainWindow::sessionConnectAt(int index, int absoluteAddr)
{
    if (absoluteAddr < 0 || absoluteAddr > 255)
        return;
    sgitemArr.at(index)->Connect(static_cast<uint8_t>(absoluteAddr));
}

void MainWindow::sessionRequestDataAt(int index)
{
    sgitemArr.at(index)->GetData();
}

std::unique_ptr<protocol::model::SgitemData> MainWindow::sessionResultAt(int index)
{
    return sgitemArr.at(index)->Result();
}

device::DeviceCapabilities MainWindow::sessionCapabilitiesAt(int index)
{
    return sgitemArr.at(index)->Capabilities();
}

bool MainWindow::sessionIsDeprecatedProtocolAt(int index)
{
    return sgitemArr.at(index)->IsDeprecatedProtocol();
}

void MainWindow::refreshSignalCellsForCurrentRange(bool preserveExcluded)
{
    pollingSignalFeature.RefreshCellsForCurrentRange(
        pollBaseAddressCurrent,
        activePollDeviceCount(),
        excluded,
        preserveExcluded);
}

void MainWindow::applySignalStatsSettings()
{
    const bool enabled = (mySettings != nullptr) ? mySettings->SignalStatsEnabled : true;
    pollingSignalFeature.ApplyEnabled(
        enabled,
        pollBaseAddressCurrent,
        activePollDeviceCount(),
        excluded);
}

app::presentation::presenters::WriteOperationsPresenter::SingleDeviceWriteContext
MainWindow::makeSingleDeviceWriteContext()
{
    return app::presentation::presenters::WriteOperationsPresenter::SingleDeviceWriteContext{
        workflow,
        workflow.deviceAddr,
        ::ui::theme::kDefaultLife,
        [this](int index) { return sessionStateAt(index); },
        [](int) {},
        [](int, const domain::PrimarySettings&) {},
        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this](const QString& text) { pollingStatusFeature.SetOperationPending(statusBarCoordinator, text); },
        [this]() { return isBusIdle(); }
    };
}

bool MainWindow::prepareSingleDeviceWrite(bool requireExclusiveWindow)
{
    if (workflow.deviceAddr >= static_cast<uint32_t>(sgitemArr.size()))
    {
        emitVerifyDataForCurrentOperation(false);
        releaseExclusiveWriteWindow();
        workflow.resumePollingFromStart();
        return false;
    }

    if (requireExclusiveWindow && !ensureExclusiveWriteWindow(static_cast<int>(workflow.deviceAddr)))
    {
        refreshActionButtonsState();
        return false;
    }

    return true;
}

std::vector<numeric::fixed> MainWindow::gasMixValuesForSensor(int sensorType)
{
    auto items = getTableItems<numeric::fixed>(
        sensorType == FLAG_CO_TYPE ? ui->carbonMonoxideTableWidget : ui->methaneTableWidget);

    std::vector<numeric::fixed> values;
    values.reserve(items->size());
    for (const auto& it : *items)
        values.push_back(it.value);
    return values;
}

void MainWindow::resetAllDevicesButton()
{
    if (!deviceBackend->IsPortOpen())
    {
        emit dataSent(0, trMain("Ошибка: COM-порт закрыт"), false);
        return;
    }

    // Broadcast reset must be immediate even while polling is in WaitConnect/WaitResponse.
    operationQueue.Clear();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.resetWaitConnectState();
    pollCadenceController.Reset();
    handleResetAllDevicesMode();
}

std::optional<int> MainWindow::activePollingRowForAbsoluteAddr(int absoluteAddr) const
{
    const int baseAddr = pollBaseAddressCurrent;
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

void MainWindow::handleSystemInfoContextAction(
    int requestedAbsoluteAddr,
    app::ui::systeminfo::SystemInfoWindow::ContextAction action,
    QWidget* dialogParent)
{
    const auto row = activePollingRowForAbsoluteAddr(requestedAbsoluteAddr);
    if (!row.has_value())
    {
        emit dataSent(0,
                      trMain("Окно системной информации открыто для датчика вне текущего диапазона опроса"),
                      false);
        return;
    }
    const int index = *row;

    QWidget* parentWindow = dialogParent != nullptr ? dialogParent : this;
    const auto askConfirm = [parentWindow](const QString& text) {
        return QMessageBox::question(parentWindow, nullptr, text, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok;
    };

    auto currentData = sgitemArr.at(index)->Result();
    const uint serial = currentData != nullptr ? currentData->Snum : 0;
    const QString deviceLabel = serial != 0
        ? QString(trMain("прибора № %1 (SN %2)")).arg(requestedAbsoluteAddr).arg(serial)
        : QString(trMain("прибора № %1")).arg(requestedAbsoluteAddr);

    if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCalibration)
    {
        if (!activate.HasAccess(app::core::access_keys::kCalibration))
            return;
        if (!askConfirm(trMain("Сбросить градуировку ") + deviceLabel + "?"))
            return;
        const int operationId = allocateUiOperationId();
        enqueueOperation(app::workflow::Mode::ResetCalibration, static_cast<uint32_t>(index), operationId);
        auto* loading = new LoadingWindow(operationId, this);
        loading->show();
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCounters)
    {
        if (!activate.HasAccess(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm(trMain("Сбросить счетчики ") + deviceLabel + "?"))
            return;
        const int operationId = allocateUiOperationId();
        enqueueOperation(app::workflow::Mode::ResetCounters, static_cast<uint32_t>(index), operationId);
        auto* loading = new LoadingWindow(operationId, this);
        loading->show();
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetLifetime)
    {
        if (!activate.HasAccess(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm(trMain("Сбросить время жизни ") + deviceLabel + "?"))
            return;
        const int operationId = allocateUiOperationId();
        enqueueOperation(app::workflow::Mode::ResetTempData, static_cast<uint32_t>(index), operationId);
        auto* loading = new LoadingWindow(operationId, this);
        loading->show();
    }
    else
    {
        return;
    }

}

void MainWindow::disconnectSessionForReset(int index)
{
    if (index < 0 || index >= static_cast<int>(sgitemArr.size()))
        return;

    sgitemArr.at(index)->Disconnect();
}

void MainWindow::disconnectAllSessionsForReset()
{
    for (auto& sgitem : sgitemArr)
        sgitem->Disconnect();
}

void MainWindow::workOrCalibTableDoubleClicked(int row, int column)
{
    Q_UNUSED(column)

    if (excluded.contains(row))
        return;

    pollingTabsFeature.OpenTrendWindowForRow({
        &deviceWindowsFeature,
        row,
        kWorkDeviceCount,
        pollBaseAddressCurrent,
        [this](int index) { return sgitemArr.at(index)->Result(); }
    });
}

void MainWindow::resetDeviceMenu(uint addr)
{
    operationQueue.Clear();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.resetWaitConnectState();
    pollCadenceController.Reset();
    const int row = static_cast<int>(addr) - pollBaseAddressCurrent;
    pollingVisualsFeature.ClearPreservedRow(row);
    pollingVisualsFeature.MarkRowStale(
        row,
        excluded,
        [this](int targetRow) {
            return pollingVisualsFeature.HasVisibleData(
                targetRow,
                ui->workModeTableWidget,
                ui->calibrationTableWidget);
        });
    redrawAllPollingTables();
    if (row >= 0)
    {
        pollingSignalFeature.UpdateCellsForRow(row, static_cast<int>(addr), activePollDeviceCount(), excluded);
    }
    const int operationId = allocateUiOperationId();
    enqueueOperation(app::workflow::Mode::ResetDevice, addr, operationId);
    progresswindow* _loading = new progresswindow(trMain("Сброс датчиков"), 1, operationId, this);
    _loading->show();
}

void MainWindow::resetCalibrationMenu(uint absoluteAddr)
{
    const int index = static_cast<int>(absoluteAddr) - pollBaseAddressCurrent;
    if (index < 0 || index >= activePollDeviceCount() || index >= static_cast<int>(sgitemArr.size()))
        return;

    auto buff = sgitemArr.at(index)->Result();

    if(buff == nullptr) return;

    QString text = trMain("Вы уверены, что хотите сбросить градуировку прибора № %1?");

    int r = QMessageBox::question(this, nullptr, text.arg(absoluteAddr),
                                  QMessageBox::Ok, QMessageBox::Cancel);
    if(r == QMessageBox::Ok)
    {
        const int operationId = allocateUiOperationId();
        enqueueOperation(app::workflow::Mode::ResetCalibration, static_cast<uint32_t>(index), operationId);
        LoadingWindow* _loading = new LoadingWindow(operationId, this);
        _loading->show();
    }
}

void MainWindow::tempCorrButton()
{
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInCalibrationRange;
    }
    if (excludedInCalibrationRange != kCalibrationDeviceCount)
    {
        const int operationId = allocateUiOperationId();
        enqueueOperation(app::workflow::Mode::WriteTempData, std::nullopt, operationId);
        progresswindow* _loading = new progresswindow(
            trMain("Корректировка температуры"),
            kCalibrationDeviceCount - excludedInCalibrationRange,
            operationId,
            this);
        _loading->show();
    }
}

void MainWindow::resetWriteCalibAllState()
{
    workflow.resetWriteCalibAllState();
    calibrationTargetRowsInProgress.clear();
}

void MainWindow::handleResetDeviceMode(int baseAddr)
{
    app::presentation::presenters::ResetPresenter::ResetDeviceContext context{
        workflow,
        baseAddr,
        static_cast<int>(sgitemArr.size()),
        kResetDeviceTimeoutTicks,
        [this](int index) { return sessionStateAt(index); },
        [this](int index) { disconnectSessionForReset(index); },
        [this](int index) { sgitemArr.at(index)->ResetDevice(); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); },
        [this](const QString& text) { pollingStatusFeature.SetOperationPending(statusBarCoordinator, text); },
        [this]() { schedulePollingResumeDelay(); }
    };
    resetPresenter.TickResetDevice(context);
}

void MainWindow::handlePollingDataSuccess(int tabIndex,
                                          int baseAddr,
                                          QTableWidget* table,
                                          int index,
                                          const protocol::model::SgitemData& data,
                                          const device::DeviceCapabilities& caps,
                                          bool deprecatedProtocol)
{
    const int absoluteAddr = baseAddr + index;
    pollingVisualsFeature.ClearRowStale(index);
    pollingVisualsFeature.ClearPreservedRow(index);
    pollingSignalFeature.MarkSuccess(absoluteAddr);
    pollingSignalFeature.RecordSuccess(absoluteAddr);
    app::presentation::polling::PollViewPresenter::SuccessContext context{
        tabIndex == Tabs::workModeTab,
        tabIndex == Tabs::calibrationTab,
        activate.HasAccess(app::core::access_keys::kTempComp),
        tempCompTableOk,
        deprecatedProtocol,
        baseAddr,
        index,
        table,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        data,
        caps,
        [this](int row, bool noReply) { pollingVisualsFeature.SetNoReply(row, noReply); },
        [this](int absoluteAddr, const protocol::model::SgitemData& rowData, const device::DeviceCapabilities& rowCaps) {
            const int baseAddr = pollBaseAddressCurrent;
            const int rowIndex = absoluteAddr - baseAddr;
            const QString protocolName =
                (rowIndex >= 0 && rowIndex < static_cast<int>(sgitemArr.size()))
                    ? sgitemArr.at(rowIndex)->ProtocolName()
                    : QStringLiteral("UNKNOWN");
            pollingTabsFeature.AppendTrendSample({
                &deviceWindowsFeature,
                &tempCompChartService,
                this,
                deviceBackend->IsPortOpen(),
                absoluteAddr,
                protocolName,
                &rowData,
                rowCaps
            });
        },
        [this]() { pollingStatusFeature.SetResponseOk(); }
    };
    pollViewPresenter.ApplySuccess(context);
    pollingSignalFeature.UpdateCellsForRow(index, absoluteAddr, activePollDeviceCount(), excluded);
    pollingStatusFeature.SetPollingExchangeResult(statusBarCoordinator, absoluteAddr, true);
}

void MainWindow::handleResetCalibrationMode()
{
    if (!prepareSingleDeviceWrite(true))
        return;

    app::presentation::presenters::ResetPresenter::ResetCalibrationContext context{
        workflow,
        static_cast<int>(sgitemArr.size()),
        kResetCalibrationDrainTicks,
        [this](int index) { return sessionStateAt(index); },
        [this](int index) { sgitemArr.at(index)->Disconnect(); },
        [this]() { return isBusIdle(); },
        [this](int index) { sgitemArr.at(index)->ResetCalibration(); },
        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this]() { refreshActionButtonsState(); },
        [this](const QString& text) { pollingStatusFeature.SetOperationPending(statusBarCoordinator, text); }
    };
    resetPresenter.TickResetCalibration(context);
}

void MainWindow::handleResetCountersMode()
{
    if (!prepareSingleDeviceWrite(true))
        return;

    auto context = makeSingleDeviceWriteContext();
    context.resetCounters = [this](int index) { sgitemArr.at(index)->ResetCounters(); };
    writeOperationsPresenter.TickResetCounters(context);
}

void MainWindow::handleResetLifetimeMode()
{
    if (!prepareSingleDeviceWrite(true))
        return;

    auto context = makeSingleDeviceWriteContext();
    context.setPrimarySettings = [this](int index, const domain::PrimarySettings& settings) {
        sgitemArr.at(index)->SetPrimarySettings(settings);
    };
    writeOperationsPresenter.TickResetLifetime(context);
}

void MainWindow::handleWaitWriteOkMode()
{
    if (!prepareSingleDeviceWrite(false))
        return;

    auto context = makeSingleDeviceWriteContext();
    writeOperationsPresenter.TickWaitWriteOk(context);
}

void MainWindow::handleResetAllDevicesMode()
{
    const int operationId = allocateUiOperationId();
    workflow.state.uiOperationId = operationId;

    operationQueue.Clear();
    pollCadenceController.Reset();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.resetWaitConnectState();
    statusBarCoordinator.SetQuery(trMain("Широковещательный сброс датчиков"));
    pollingVisualsFeature.ClearAllPreserved();
    pollingVisualsFeature.MarkRowsStaleForActiveRange(
        activePollDeviceCount(),
        excluded,
        [this](int row) {
            return pollingVisualsFeature.HasVisibleData(
                row,
                ui->workModeTableWidget,
                ui->calibrationTableWidget);
        });
    redrawAllPollingTables();
    refreshSignalCellsForCurrentRange(true);

    disconnectAllSessionsForReset();
    deviceBackend->ResetDeviceBroadcast();
    disconnectAllSessionsForReset();

    broadcastResetPollTimerWasActive = (pollTimer != nullptr && pollTimer->isActive());
    if (pollTimer != nullptr && !pollTimer->isActive())
        pollTimer->start(kPollDriverTickMs);
    broadcastResetInProgress = true;
    broadcastResetActiveDeviceCount = activePollDeviceCount();
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    broadcastResetIdleDeadlineMs = nowMs + 1500;
    broadcastResetResumeAtMs = 0;
    resetPollingResumeAtMs = 0;
}

void MainWindow::handlePollingNoReply(int baseAddr, QTableWidget* table, int index)
{
    const int absoluteAddr = baseAddr + index;
    pollingVisualsFeature.ClearRowStale(index);
    pollingVisualsFeature.ClearPreservedRow(index);
    pollingSignalFeature.MarkNoReply(absoluteAddr);
    pollingSignalFeature.RecordError(absoluteAddr);
    app::presentation::polling::PollViewPresenter::NoReplyContext context{
        baseAddr,
        index,
        table,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        [this](int row, bool noReply) { pollingVisualsFeature.SetNoReply(row, noReply); },
        [this](int absoluteAddr) { deviceWindowsFeature.ClearSystemInfoWindow(absoluteAddr); },
        [this]() { pollingStatusFeature.SetResponseNoReply(); }
    };
    pollViewPresenter.ApplyNoReply(context);
    pollingSignalFeature.UpdateCellsForRow(index, absoluteAddr, activePollDeviceCount(), excluded);
    pollingStatusFeature.SetPollingExchangeResult(statusBarCoordinator, absoluteAddr, false);
}

void MainWindow::handlePollingAfterResponse(int tabIndex, int index)
{
    Q_UNUSED(index);
    app::presentation::polling::PollViewPresenter::AfterResponseContext context{
        tabIndex == Tabs::calibrationTab,
        [this]() { gasMixRadioButtons(); },
        [this]() {}
    };
    pollViewPresenter.ApplyAfterResponse(context);
}

app::presentation::polling::PollRowStylePresenter::RedrawContext
MainWindow::makePollingRowStyleContext(QTableWidget* table)
{
    return app::presentation::polling::PollRowStylePresenter::RedrawContext{
        table,
        workflow.pollIndex,
        [this](int index) {
            if (pollingVisualsFeature.HasPreservedState(index))
            {
                auto state = pollingVisualsFeature.PreservedState(index);
                state.excluded = excluded.contains(index);
                return state;
            }
            return pollingVisualsFeature.CurrentState(
                index,
                excluded,
                [this](int row) {
                    return row >= 0 &&
                           row < static_cast<int>(sgitemArr.size()) &&
                           sgitemArr.at(row)->GetState().Connected;
                },
                [this](int row) {
                    return row >= 0 &&
                           row < static_cast<int>(sgitemArr.size()) &&
                           sgitemArr.at(row)->IsDeprecatedProtocol();
                });
        }
    };
}

void MainWindow::redrawPollingTableForTab(int tabIndex)
{
    if (tabIndex == Tabs::workModeTab)
        redrawPollingRows(ui->workModeTableWidget);
    else if (tabIndex == Tabs::calibrationTab)
        redrawPollingRows(ui->calibrationTableWidget);
}

void MainWindow::redrawPollingRows(QTableWidget* table)
{
    if (table == nullptr)
        return;

    pollRowStylePresenter.RedrawRows(makePollingRowStyleContext(table));
    if (table == ui->calibrationTableWidget)
        applyCalibrationSelectionHeaderHighlight();
}

void MainWindow::redrawAllPollingTables()
{
    redrawPollingRows(ui->workModeTableWidget);
    redrawPollingRows(ui->calibrationTableWidget);
}

void MainWindow::handleRangeOperationMode(int addr)
{
    app::presentation::controllers::RangeOperationDispatcher::Context context{};
    context.mode = workflow.currentMode;
    context.addr = addr;
    context.onResetDevice = [this](int baseAddr) { handleResetDeviceMode(baseAddr); };
    context.onWriteTempData = [this](int baseAddr) { handleWriteTempDataMode(baseAddr); };
    context.onResetCalibration = [this]() { handleResetCalibrationMode(); };
    context.onResetCounters = [this]() { handleResetCountersMode(); };
    context.onResetLifetime = [this]() { handleResetLifetimeMode(); };
    context.onWaitWriteOk = [this]() { handleWaitWriteOkMode(); };
    context.onWriteCalib = [this]() { handleWriteCalibMode(); };
    context.onWriteCalibAll = [this, addr]() { handleWriteCalibAllMode(addr); };
    context.onResetAllDevices = [this]() { handleResetAllDevicesMode(); };
    rangeOperationDispatcher.Dispatch(context);
}

void MainWindow::handleWriteTempDataMode(int addr)
{
    app::presentation::presenters::WriteOperationsPresenter::TempWriteContext context{
        workflow,
        excluded,
        activePollDeviceCount(),
        addr,
        ui->TempSpinBox->value(),
        [this](int index) { return sessionStateAt(index).Connected; },
        [this](int index) { return sgitemArr.at(index)->GetGasType(); },
        [this](int index, int absoluteAddr) { sessionConnectAt(index, absoluteAddr); },
        [this](int index) { return sessionStateAt(index); },
        [this](int index) { sessionRequestDataAt(index); },
        [this](int index) { return sessionResultAt(index); },
        [this](int index, int8_t temp) { sgitemArr.at(index)->SetTempCorr(temp); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); }
    };
    writeOperationsPresenter.TickTempWrite(context);
}

void MainWindow::handleWriteCalibMode()
{
    if (!ensureExclusiveWriteWindow(static_cast<int>(workflow.deviceAddr)))
    {
        refreshActionButtonsState();
        return;
    }

    app::presentation::presenters::CalibrationWritePresenter::SingleCalibrationContext context{
        workflow,
        pollBaseAddressCurrent,
        currentGasMix,
        static_cast<uint>(activate.GetOrgID()),
        [this](int index) { return sessionStateAt(index); },
        [this](int index, int absoluteAddr) { sessionConnectAt(index, absoluteAddr); },
        [this](int index) { sessionRequestDataAt(index); },
        [this](int index) { return sessionResultAt(index); },
        [this](int sensorType) { return gasMixValuesForSensor(sensorType); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings1(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings2(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings3(value, orgId); },
        [this](bool success) { emitVerifyDataForCurrentOperation(success); }
    };
    calibrationWritePresenter.TickSingle(context);
    if (workflow.currentMode == app::workflow::Mode::SendRequestData)
        releaseExclusiveWriteWindow();
}

void MainWindow::handleWriteCalibAllMode(int addr)
{
    app::presentation::presenters::CalibrationWritePresenter::BatchCalibrationContext context{
        workflow,
        excluded,
        calibrationTargetRowsInProgress,
        activePollDeviceCount(),
        addr,
        currentGasMix,
        static_cast<uint>(activate.GetOrgID()),
        [this](int index) { return sessionStateAt(index); },
        [this](int index, int absoluteAddr) { sessionConnectAt(index, absoluteAddr); },
        [this](int index) { sessionRequestDataAt(index); },
        [this](int index) { return sessionResultAt(index); },
        [this](int sensorType) { return gasMixValuesForSensor(sensorType); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings1(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings2(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings3(value, orgId); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); }
    };
    calibrationWritePresenter.TickBatch(context);
    if (workflow.currentMode == app::workflow::Mode::SendRequestData)
        resetWriteCalibAllState();
}

void MainWindow::togglePollRow(int row)
{
    if (headerDragSelectionController.ConsumeSuppressNextClick())
        return;

    const int maxRowsForTab = activePollDeviceCount();
    if (row < 0 || row >= maxRowsForTab)
        return;

    const bool nowExcluded = !excluded.contains(row);
    setRowExcluded(row, nowExcluded);

    const int tabIndex = ui->tabWidget->currentIndex();
    if (tabIndex == Tabs::workModeTab)
        redrawPollingRows(ui->workModeTableWidget);
    else if (tabIndex == Tabs::calibrationTab)
        redrawPollingRows(ui->calibrationTableWidget);
    syncExcludedRowInteractivity();

    if (tabIndex == Tabs::calibrationTab)
        gasMixRadioButtons();
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->HandleViewportEvent(watched, event);
        primarySettingsTab_->HandleSpinSyncArming(watched, event, kPrimarySpinButtonWidthPx);
    }

    const app::presentation::controllers::HeaderDragSelectionController::Context context{
        ui->workModeTableWidget->verticalHeader(),
        ui->calibrationTableWidget->verticalHeader(),
        [this](QHeaderView*) { return activePollDeviceCount(); },
        [this](int start, int end, QHeaderView*, bool excludeRange) {
            for (int row = start; row <= end; ++row)
                setRowExcluded(row, excludeRange);
            const int tabIndex = ui->tabWidget->currentIndex();
            redrawPollingTableForTab(tabIndex);
            syncExcludedRowInteractivity();
            if (tabIndex == Tabs::calibrationTab)
                gasMixRadioButtons();
        }};
    headerDragSelectionController.HandleEvent(watched, event, context);

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::tabChanged(int index)
{
    if (index != Tabs::settingsTab)
        cancelPrimaryReadRequest();

    app::presentation::controllers::TabFlowCoordinator::Context context{
        index,
        lastTabIndex,
        Tabs::workModeTab,
        Tabs::calibrationTab,
        kDedicatedDeviceSessionIndex,
        kPollDriverTickMs,
        workflow.pollIndex,
        [this](int sessionIndex) {
            if (sessionIndex >= 0 && sessionIndex < static_cast<int>(sgitemArr.size()))
                sgitemArr.at(sessionIndex)->Disconnect();
        },
        [this](int tabIndex) -> QTableWidget* {
            if (tabIndex == Tabs::workModeTab)
                return ui->workModeTableWidget;
            if (tabIndex == Tabs::calibrationTab)
                return ui->calibrationTableWidget;
            return nullptr;
        },
        [this](QTableWidget* table, bool clear) { resetTableVHeader(table, clear); },
        [this]() { pollCadenceController.Reset(); },
        [this]() { workflow.currentMode = app::workflow::Mode::SendRequestData; },
        [this](int intervalMs) { pollTimer->start(intervalMs); },
        [this, index]() {
            pollingVisualsFeature.MarkRowsStaleForActiveRange(
                activePollDeviceCount(),
                excluded,
                [this](int row) {
                    return pollingVisualsFeature.HasVisibleData(
                        row,
                        ui->workModeTableWidget,
                        ui->calibrationTableWidget);
                });
            redrawAllPollingTables();
            refreshSignalCellsForCurrentRange();
            pollingTabEntryWarmupInProgress = true;
            pollingTabEntryIdleDeadlineMs =
                QDateTime::currentMSecsSinceEpoch() + kPollingTabEntryIdleWaitMs;
            utils::TraceLogger::Write("tabflow",
                QString("polling-tab-enter tab=%1 base=%2 active=%3")
                    .arg(index)
                    .arg(pollBaseAddressCurrent)
                    .arg(activePollDeviceCount()));
        },
        [this](int tabIndex, QTableWidget* table) {
            workflow.state.connectProbeBudget = 0;
            workflow.state.transientNoReplyBudget = 0;
            pollingSignalFeature.ResetScheduling();
            redrawPollingRows(table);
            syncExcludedRowInteractivity();
            applyPolledDeviceCountToTables();
            if (tabIndex == Tabs::calibrationTab)
                gasMixRadioButtons();
            refreshAddressControlPanel();
            refreshActionButtonsState();
        },
        [this](int) {
            refreshAddressControlPanel();
            refreshActionButtonsState();
        }};
    tabFlowCoordinator.HandleTabChanged(context);
}

void MainWindow::resetTableVHeader(QTableWidget* table, bool clear)
{
    if (table == nullptr)
        return;

    int row = pollBaseAddressCurrent;
    for (int i = 0; i < table->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        auto* headerItem = table->verticalHeaderItem(i);
        if (headerItem != nullptr)
            headerItem->setText(str);
    }
}
void MainWindow::addrSpinChanged2(int value)
{
    settingsAddressCurrent = value;
    if (kDedicatedDeviceSessionIndex < 0 || kDedicatedDeviceSessionIndex >= static_cast<int>(sgitemArr.size()))
        return;
    sgitemArr.at(kDedicatedDeviceSessionIndex)->Disconnect();
    refreshAddressControlPanel();
}

void MainWindow::addrSpinChanged(int value)
{
    pollBaseAddressCurrent = value;
    pollingVisualsFeature.ClearAllStale();
    pollingVisualsFeature.ClearAllPreserved();

    for(auto& sgitem : sgitemArr)
        sgitem->Disconnect();

    deviceWindowsFeature.SyncSystemInfoPermissions({
        activate.HasAccess(app::core::access_keys::kCalibration),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        [this](int absoluteAddr) { return isAbsoluteAddrInActivePollRange(absoluteAddr); }
    });
    tabChanged(ui->tabWidget->currentIndex());

    resetTableVHeader(ui->workModeTableWidget);
    resetTableVHeader(ui->calibrationTableWidget);
    refreshSignalCellsForCurrentRange();
    refreshAddressControlPanel();
}

void MainWindow::calibrateAll()
{
    if(!calibTableOk)
        return;

    QVector<int> selectedRowsRaw;
    QVector<int> selectedRowsEligible;
    const auto selected = ui->calibrationTableWidget->selectionModel()->selectedRows();
    for (const QModelIndex& idx : selected)
    {
        const int row = idx.row();
        if (row < 0 || row >= kCalibrationDeviceCount)
            continue;
        if (!selectedRowsRaw.contains(row))
            selectedRowsRaw.append(row);
        if (isCalibrationEligibleRow(row) && !selectedRowsEligible.contains(row))
            selectedRowsEligible.append(row);
    }
    std::sort(selectedRowsRaw.begin(), selectedRowsRaw.end());
    std::sort(selectedRowsEligible.begin(), selectedRowsEligible.end());

    const bool useSelectedRowsMode = selectedRowsRaw.size() > 1;
    QVector<int> targetRows;
    calibrationTargetRowsInProgress.clear();
    int progressTotal = 0;
    if (useSelectedRowsMode)
    {
        targetRows = selectedRowsEligible;
        calibrationTargetRowsInProgress = targetRows;
        progressTotal = targetRows.count();
    }
    else
    {
        const int activeCount = activePollDeviceCount();
        for (int row = 0; row < activeCount && row < kCalibrationDeviceCount; ++row)
        {
            if (isCalibrationEligibleRow(row))
                targetRows.append(row);
            if (!excluded.contains(row))
                ++progressTotal;
        }
    }

    if ((useSelectedRowsMode && targetRows.isEmpty()) || progressTotal <= 0)
        return;

    const int operationId = allocateUiOperationId();
    progresswindow* _loading = new progresswindow(trMain("Градуировка датчиков"), progressTotal, operationId, this);
    _loading->show();
    workflow.resetWriteCalibAllState();
    enqueueOperation(app::workflow::Mode::WriteCalibAll, std::nullopt, operationId);
}

void MainWindow::writeButton()
{
    const int operationId = allocateUiOperationId();
    LoadingWindow* _loading = new LoadingWindow(operationId, this);
    _loading->show();
    if(ui->tabWidget->currentIndex() == Tabs::settingsTab)
        handleSettingsTabWrite(operationId);
    else
        handleCalibrationTabWrite(operationId);
}

void MainWindow::handleSettingsTabWrite(int uiOperationId)
{
    app::presentation::settings::PrimarySettingsCoordinator::WriteContext context;
    context.feature = &primarySettingsFeature;
    context.verifySettings = [this]() {
        settingsTableOk = verifySettingsTab();
        return settingsTableOk;
    };
    context.textAtRow = [this](int row) { return primarySettingsValueAt(row); };
    context.makeWriteContext = [this](const std::function<QString(int)>& textAtRow) {
        return makePrimarySettingsWriteContext(textAtRow);
    };
    context.onWriteResult = [this](const app::features::primarysettings::PrimarySettingsFeature::WriteResult& result) {
        newSettings = result.primarySettings;
        newTCompSettings = result.tempComp;
        writeTempCompAfterPrimary = result.writeTempCompAfterPrimary;
    };
    context.onVerifyData = [this](bool success) { emitVerifyDataForCurrentOperation(success); };
    context.enqueueWriteSettings = [this, uiOperationId]() {
        enqueueOperation(app::workflow::Mode::WriteSettings, std::nullopt, uiOperationId);
    };
    primarySettingsCoordinator.HandleWrite(context);
}

void MainWindow::handleCalibrationTabWrite(int uiOperationId)
{
    enqueueOperation(app::workflow::Mode::WriteCalib, sender()->property("row").toUInt(), uiOperationId);
}

QString MainWindow::primarySettingsValueAt(int row) const
{
    return primarySettingsTab_ == nullptr ? QString() : primarySettingsTab_->ValueAt(row);
}

int MainWindow::allocateUiOperationId()
{
    return nextUiOperationId++;
}

void MainWindow::emitVerifyDataForCurrentOperation(bool success)
{
    const int operationId = std::max(0, workflow.state.uiOperationId);
    emit verifyData(operationId, success);
    workflow.state.uiOperationId = 0;
}

void MainWindow::emitDataSentForCurrentOperation(const QString& text, bool success)
{
    const int operationId = std::max(0, workflow.state.uiOperationId);
    emit dataSent(operationId, text, success);
}

void MainWindow::emitEndDataSendingForCurrentOperation()
{
    const int operationId = std::max(0, workflow.state.uiOperationId);
    emit endDataSending(operationId);
    workflow.state.uiOperationId = 0;
}

void MainWindow::enqueueOperation(app::workflow::Mode mode, std::optional<uint32_t> deviceAddr, int uiOperationId)
{
    operationQueue.Enqueue({mode, deviceAddr, uiOperationId});
}

void MainWindow::showTempCompChartForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount || row >= static_cast<int>(sgitemArr.size()))
        return;

    const int absoluteAddr = pollBaseAddressCurrent + row;
    const auto state = sgitemArr.at(row)->GetState();
    auto data = sgitemArr.at(row)->Result();
    app::ui::services::TempCompChartService::Context context;
    context.parent = this;
    context.absoluteAddr = absoluteAddr;
    context.portOpen = deviceBackend->IsPortOpen();
    context.connected = state.Connected;
    context.data = data.get();
    context.capabilities = sgitemArr.at(row)->Capabilities();
    context.createIfMissing = true;
    tempCompChartService.ShowFromContext(context);
}

void MainWindow::cancelPrimaryReadRequest()
{
    ++primaryReadRequestSeq;
    primaryReadIoIssued = false;
    setPrimaryReadInProgress(false);
    releaseExclusiveWriteWindow();
}

void MainWindow::readSettingsButton()
{
    const int index = kDedicatedDeviceSessionIndex;
    if (index < 0 || index >= static_cast<int>(sgitemArr.size()))
        return;

    const int targetAddr = settingsAddressCurrent;
    if (targetAddr < 0)
    {
        primaryReadIoIssued = false;
        setPrimaryReadInProgress(false);
        releaseExclusiveWriteWindow();
        emit verifyData(0, false);
        statusBarCoordinator.SetQuery(
            QString(trMain("<span style=\"color:#b26a00; font-weight:600;\">Выберите сетевой адрес датчика</span>")));
        return;
    }
    ++primaryReadRequestSeq;
    const int requestId = primaryReadRequestSeq;
    primaryReadIoIssued = false;
    setPrimaryReadInProgress(true);
    tryReadPrimarySettingsWithRetry(requestId, targetAddr, 25);
}

void MainWindow::tryReadPrimarySettingsWithRetry(int requestId, int targetAddr, int attemptsLeft)
{
    if (requestId != primaryReadRequestSeq)
        return;

    if (ui->tabWidget->currentIndex() != Tabs::settingsTab)
    {
        cancelPrimaryReadRequest();
        return;
    }

    const int index = kDedicatedDeviceSessionIndex;
    if (index < 0 || index >= static_cast<int>(sgitemArr.size()))
    {
        primaryReadIoIssued = false;
        setPrimaryReadInProgress(false);
        releaseExclusiveWriteWindow();
        return;
    }

    if (!ensureExclusiveWriteWindow(index))
    {
        if (attemptsLeft <= 0)
        {
            primaryReadIoIssued = false;
            setPrimaryReadInProgress(false);
            releaseExclusiveWriteWindow();
            emit verifyData(0, false);
            statusBarCoordinator.SetQuery(
                QString(trMain("<span style=\"color:#b42318; font-weight:600;\">Запрос к датчику %1: обрыв</span>"))
                    .arg(targetAddr));
            return;
        }

        QTimer::singleShot(80, this, [this, requestId, targetAddr, attemptsLeft]() {
            tryReadPrimarySettingsWithRetry(requestId, targetAddr, attemptsLeft - 1);
        });
        return;
    }

    auto& session = *sgitemArr.at(index);
    const auto snapshot = session.Snapshot();
    const bool sameAddressSnapshot = (targetAddr == 0)
        ? false
        : (snapshot.data != nullptr && snapshot.data->Nnum == targetAddr);
    const bool ready = snapshot.state.Connected &&
                       !snapshot.state.Busy &&
                       snapshot.state.NoError &&
                       snapshot.data != nullptr &&
                       primaryReadIoIssued;
    if (ready)
    {
        app::presentation::settings::PrimarySettingsCoordinator::ReadContext context;
        context.feature = &primarySettingsFeature;
        context.snapshot = snapshot;
        context.makeReadContext = [this](bool isDeprecated) {
            return makePrimarySettingsReadContext(isDeprecated);
        };
        context.onReadResult = [this](const app::features::primarysettings::PrimarySettingsFeature::ReadResult& result) {
            pollingStatusFeature.SetResponseOk();
            applyPrimarySettingsReadResult(result);
        };
        context.onFinalizeRead = [this]() { finalizePrimarySettingsRead(); };
        if (!primarySettingsCoordinator.HandleRead(context))
        {
            primaryReadIoIssued = false;
            setPrimaryReadInProgress(false);
            releaseExclusiveWriteWindow();
        }
        return;
    }

    if (attemptsLeft <= 0)
    {
        primaryReadIoIssued = false;
        setPrimaryReadInProgress(false);
        releaseExclusiveWriteWindow();
        emit verifyData(0, false);
        statusBarCoordinator.SetQuery(
            QString(trMain("<span style=\"color:#b42318; font-weight:600;\">Запрос к датчику %1: обрыв</span>"))
                .arg(targetAddr));
        return;
    }

    if (snapshot.state.Busy)
    {
        // Wait for the current connect/read step to finish before issuing the next command.
    }
    else if (!primaryReadIoIssued)
    {
        pollingStatusFeature.PulseTx();
        if (!snapshot.state.Connected || !sameAddressSnapshot)
            session.Connect(static_cast<uint8_t>(targetAddr));
        else
            session.GetData();
        primaryReadIoIssued = true;
    }
    else if (!snapshot.state.Connected && targetAddr != 0)
    {
        pollingStatusFeature.PulseTx();
        session.Connect(static_cast<uint8_t>(targetAddr));
    }
    else
    {
        pollingStatusFeature.PulseTx();
        session.GetData();
    }

    QTimer::singleShot(80, this, [this, requestId, targetAddr, attemptsLeft]() {
        tryReadPrimarySettingsWithRetry(requestId, targetAddr, attemptsLeft - 1);
    });
}

void MainWindow::finalizePrimarySettingsRead()
{
    app::presentation::settings::PrimarySettingsCoordinator::FinalizeReadContext context;
    context.syncUnifiedFromLegacy = [this]() { syncPrimarySettingsUnifiedFromLegacy(); };
    context.verifyTempComp = [this]() { verifyTempCompTab(); };
    context.refreshWriteAvailability = [this]() { refreshSettingsWriteAvailability(); };
    primarySettingsCoordinator.FinalizeRead(context);
    primaryReadIoIssued = false;
    setPrimaryReadInProgress(false);
    releaseExclusiveWriteWindow();
}

void MainWindow::initHotkeys()
{
    keyCtrlTab = new QShortcut(this);
    keyCtrlTab->setKey(Qt::CTRL | Qt::Key_Tab);
    connect(keyCtrlTab, SIGNAL(activated()), SLOT(nextTab()));
}

void MainWindow::nextTab()
{
    int count = ui->tabWidget->count();
    int index = ui->tabWidget->currentIndex();
    if(index == count - 1)
        ui->tabWidget->setCurrentIndex(0);
    else
        ui->tabWidget->setCurrentIndex(++index);
}

void MainWindow::readSettingsFile()
{
    mySettings = std::make_unique<app::core::Settings>();

    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix1, QString::number(mySettings->MethaneGasMix1));
    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix2, QString::number(mySettings->MethaneGasMix2));
    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix3, QString::number(mySettings->MethaneGasMix3));
    setGasMixTableItem(GasType::CarbonMonoxide, GasMixTable::GasMix1,
                       QString::number(mySettings->CarbonMonoxideGasMix1));
    setGasMixTableItem(GasType::CarbonMonoxide, GasMixTable::GasMix2,
                       QString::number(mySettings->CarbonMonoxideGasMix2));
}

void MainWindow::gasMixRadioButtons()
{
    if(!calibTableOk)
    {
        setEnabledGasMixAllButton(currentGasMix, false);
        return;
    }

    int _currentGasMix = currentGasMix;
    if(ui->setGasMix1RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix1;
    if(ui->setGasMix2RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix2;
    if(ui->setGasMix3RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix3;

    if(currentGasMix != _currentGasMix)
    {
        setEnabledGasMixAllButton(currentGasMix, false);
    }
    currentGasMix = _currentGasMix;
    setEnabledGasMixAllButton(_currentGasMix, true);
}

void MainWindow::setEnabledGasMixAllButton(int gasMix, bool enable)
{
    ui->calibrateSelectedButton->setProperty("gas_enabled", enable);
    updateCurrentGasMixLabel(gasMix);
    updateCalibrateSelectedActionState();
}

void MainWindow::updateCurrentGasMixLabel(int gasMix)
{
    if (currentGasMixLabel == nullptr)
        return;
    currentGasMixLabel->setText(trMain("Текущий ПГС: ") + gasMixLabel(gasMix));
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    pollingStatusFeature.ShowActionResultToast(this, statusBarCoordinator, text, success);
}

bool MainWindow::isBusIdle()
{
    if (deviceBackend == nullptr)
        return true;
    return deviceBackend->IsTransportIdle(static_cast<int>(sgitemArr.size()));
}

bool MainWindow::ensureExclusiveWriteWindow(int targetIndex)
{
    if (targetIndex < 0 || targetIndex >= static_cast<int>(sgitemArr.size()))
        return false;

    if (!exclusiveWriteWindowActive || exclusiveWriteWindowTarget != targetIndex)
    {
        for (int i = 0; i < static_cast<int>(sgitemArr.size()); ++i)
        {
            if (i == targetIndex)
                continue;
            sgitemArr.at(i)->Disconnect();
        }
        exclusiveWriteWindowActive = true;
        exclusiveWriteWindowTarget = targetIndex;
        workflow.resetWaitConnectState();
        return false;
    }

    if (!isBusIdle())
    {
        ++workflow.state.waitConnectTicks;
        return false;
    }

    workflow.resetWaitConnectState();
    return true;
}

void MainWindow::releaseExclusiveWriteWindow()
{
    exclusiveWriteWindowActive = false;
    exclusiveWriteWindowTarget = -1;
    workflow.resetWaitConnectState();
}

void MainWindow::typeGasDetector()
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
        setPrimary(kPrimaryRowThreshold1, QString::number(mySettings->CarbonMonoxideThreshold1));
        setPrimary(kPrimaryRowThreshold2, QString::number(mySettings->CarbonMonoxideThreshold2));
        setPrimary(kPrimaryRowOverload, QString::number(mySettings->CarbonMonoxideOverload));
    }
    else
    {
        setPrimary(kPrimaryRowThreshold1, QString::number(mySettings->MethaneThreshold1));
        setPrimary(kPrimaryRowThreshold2, QString::number(mySettings->MethaneThreshold2));
        setPrimary(kPrimaryRowOverload, QString::number(mySettings->MethaneOverload));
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
    verifyTempCompTab();
    settingsTabChanged();
}

void MainWindow::defaultButton()
{
    ui->lifeCounterSpinBox->setValue(::ui::theme::kDefaultLife);
}

void MainWindow::setGasMixTableItem(int type, int indexColumn, const QString& value)
{
    switch(type)
    {
    case GasType::Methane:
        ui->methaneTableWidget->item(0, indexColumn)->setText(value);
        break;
    case GasType::CarbonMonoxide:
        ui->carbonMonoxideTableWidget->item(0, indexColumn)->setText(value);
        break;
    }
}

void MainWindow::setItemColor(QTableWidgetItem* item, QColor color)
{
    if(item != nullptr)
        item->setBackground(color);
}

void MainWindow::settingsTabChanged()
{
    refreshSettingsWriteAvailability();
}

void MainWindow::refreshSettingsWriteAvailability()
{
    ui->writeSettingsButton->setEnabled(verifySettingsTab());
}

bool MainWindow::verifySettingsTab()
{
    auto* primaryTable = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
    if (primaryTable == nullptr)
    {
        settingsTableOk = false;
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
    const auto context = makePrimarySettingsValidationContext(textAt, setRowColor);

    const auto result = primarySettingsFeature.Validate(context);
    tempCompTableOk = result.tempCompTableOk;
    settingsTableOk = result.settingsTableOk;
    return settingsTableOk;
}

void MainWindow::verifyCalibrationTab()
{
    bool ok = verifyCarbonMonoxideTable() & verifyMethaneTable();
    if (ok)
        mySettings->saveSettings();
    calibTableOk = ok;
    gasMixRadioButtons();
}

void MainWindow::verifyTempCompTab()
{
    auto* primaryTable = primarySettingsTab_ == nullptr ? nullptr : primarySettingsTab_->Table();
    if (primaryTable == nullptr)
    {
        tempCompTableOk = false;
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

    const auto result = primarySettingsFeature.ValidateTempComp(context);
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
    tempCompTableOk = result.tempCompTableOk;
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

bool MainWindow::verifyCarbonMonoxideTable()
{
    auto table = ui->carbonMonoxideTableWidget;
    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    typedef numeric::fixed fixed;
    std::array<Range<fixed>, 2> range = {
        Range<fixed>(CarbonMonoxideGasMix1Min, CarbonMonoxideGasMix1Max),
        Range<fixed>(CarbonMonoxideGasMix2Min, CarbonMonoxideGasMix2Max)
    };

    // Проверка возрастающей последовательности
    for(int i = 0; i < (int)items->size(); i++){

        auto& current = items->at(i);
        auto& preview = items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok ||
            (i > 0 && current.value <= preview.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if(i > 0) setItemColor(preview.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if(!range.at(i).Contains(current.value))
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if(ok)
    {
        mySettings->CarbonMonoxideGasMix1 = items->at(0).value;
        mySettings->CarbonMonoxideGasMix2 = items->at(1).value;
    }
    table->blockSignals(false);
    return ok;
}

bool MainWindow::verifyMethaneTable()
{
    auto table = ui->methaneTableWidget;
    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    typedef numeric::fixed fixed;
    std::array<Range<fixed>, 3> range = {
        Range<fixed>(MethaneGasMix1Min, MethaneGasMix1Max),
        Range<fixed>(MethaneGasMix2Min, MethaneGasMix2Max),
        Range<fixed>(MethaneGasMix3Min, MethaneGasMix3Max),
    };

    // Проверка возрастающей последовательности
    for(int i = 0; i < (int)items->size(); i++){
        auto& current = items->at(i);
        auto& preview = items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok ||
                (i > 0 && current.value <= preview.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if(i > 0) setItemColor(preview.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if(!range.at(i).Contains(current.value))
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if(ok)
    {
        mySettings->MethaneGasMix1 = items->at(0).value;
        mySettings->MethaneGasMix2 = items->at(1).value;
        mySettings->MethaneGasMix3 = items->at(2).value;
    }
    table->blockSignals(false);
    return ok;
}

void MainWindow::settingsButton()
{
    SettingsWindow* _settings = new SettingsWindow(mySettings.get(), this);
    _settings->setAttribute(Qt::WA_DeleteOnClose);
    connect(_settings, &QObject::destroyed, this, [this]() { applySignalStatsSettings(); });
    _settings->show();
}

void MainWindow::startButton()
{    
    if (ui->actionStart->isChecked())
    {
        operationQueue.Clear();
        autoReconnectTicksLeft = 0;
        if (deviceBackend->OpenPort(mySettings->PortName))
        {
            broadcastResetInProgress = false;
            broadcastResetPollTimerWasActive = false;
            broadcastResetIdleDeadlineMs = 0;
            broadcastResetResumeAtMs = 0;
            resetPollingResumeAtMs = 0;
            broadcastResetActiveDeviceCount = 0;
            applySignalStatsSettings();
            ui->actionStart->setToolTip(trMain("Остановить"));
            for (auto& sgitem : sgitemArr)
            {
                sgitem->OpenProtocol(false);
                sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
            }

            workflow.currentMode = app::workflow::Mode::SendRequestData;
            pollCadenceController.Reset();
            pollingStatusFeature.ResetPollingStats();
            pollingSignalFeature.ResetStats();
            pollingVisualsFeature.ClearAllNoReply();
            pollingVisualsFeature.ClearAllStale();
            pollingVisualsFeature.ClearAllPreserved();
            pollingSignalFeature.ResetScheduling();
            ui->actionResetDevices->setVisible(true);
            ui->actionSettings->setEnabled(false);
            ui->actionLicenseKey->setEnabled(false);
            statusBarCoordinator.SetPort(mySettings->PortName);
            pollingStatusFeature.SetIoVisible(true);
            pollingStatusFeature.ResetIoIndicators();

            settingsAddressCurrent = 0;
            pollDeviceCountCurrent = 12;
            pollBaseAddressCurrent = 1;
            ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
            ui->tabWidget->setVisible(true);
            if (ui->workToolbarContainer != nullptr)
                ui->workToolbarContainer->setVisible(false);
            if (ui->calibrationToolbarContainer != nullptr)
                ui->calibrationToolbarContainer->setVisible(false);
            refreshSignalCellsForCurrentRange();
            refreshAddressControlPanel();
            refreshActionButtonsState();
        }
        else
        {
            ui->actionStart->setChecked(false);
            pollingStatusFeature.SetIoVisible(false);
            statusBarCoordinator.SetQuery(trMain("Ошибка открытия порта"));
            QMessageBox::critical(this, nullptr, trMain("Ошибка открытия порта"), QMessageBox::Ok);
        }
    }
    else
    {  
        broadcastResetInProgress = false;
        broadcastResetPollTimerWasActive = false;
        broadcastResetIdleDeadlineMs = 0;
        broadcastResetResumeAtMs = 0;
        resetPollingResumeAtMs = 0;
        broadcastResetActiveDeviceCount = 0;
        operationQueue.Clear();
        autoReconnectTicksLeft = 0;
        resetWriteCalibAllState();
        ui->actionStart->setToolTip(trMain("Запустить"));
        for (auto& sgitem : sgitemArr)
            sgitem->CloseProtocol();

        ui->actionResetDevices->setVisible(false);
        ui->tabWidget->setVisible(false);
        ui->actionSettings->setEnabled(true);
        ui->actionLicenseKey->setEnabled(true);
        statusBarCoordinator.ClearPort();
        statusBarCoordinator.ClearAll();
        pollingStatusFeature.SetIoVisible(false);
        pollingStatusFeature.ResetPollingStats();
        pollingStatusFeature.ResetIoIndicators();
        pollCadenceController.Reset();
        pollingSignalFeature.ResetStats();
        pollingVisualsFeature.ClearAllNoReply();
        pollingVisualsFeature.ClearAllStale();
        pollingVisualsFeature.ClearAllPreserved();
        pollingSignalFeature.ResetScheduling();
        resetPollingResumeAtMs = 0;
        refreshSignalCellsForCurrentRange();
        releaseExclusiveWriteWindow();
        deviceBackend->ClosePort();
        refreshActionButtonsState();
    }
}

void MainWindow::tryAutoReconnectPort()
{
    if (!ui->actionStart->isChecked())
        return;

    if (deviceBackend->IsPortOpen())
    {
        autoReconnectTicksLeft = 0;
        return;
    }

    if (autoReconnectTicksLeft > 0)
    {
        --autoReconnectTicksLeft;
        return;
    }
    autoReconnectTicksLeft = kAutoReconnectIntervalTicks;

    if (!deviceBackend->OpenPort(mySettings->PortName))
    {
        statusBarCoordinator.SetQuery(trMain("Ожидание COM-порта ") + mySettings->PortName);
        return;
    }

    for (auto& sgitem : sgitemArr)
    {
        sgitem->OpenProtocol(false);
        sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
        sgitem->Disconnect();
    }
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    pollCadenceController.Reset();
    statusBarCoordinator.SetQuery(trMain("COM-порт восстановлен: ") + mySettings->PortName);
}

void MainWindow::schedulePollingResumeDelay()
{
    const qint64 resumeAtMs = QDateTime::currentMSecsSinceEpoch() + kBroadcastResetPollHoldMs;
    resetPollingResumeAtMs = std::max(resetPollingResumeAtMs, resumeAtMs);
}

void MainWindow::processBroadcastResetProgress()
{
    if (!broadcastResetInProgress)
        return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (broadcastResetResumeAtMs > 0)
    {
        if (nowMs < broadcastResetResumeAtMs)
            return;

        if (!broadcastResetPollTimerWasActive && pollTimer != nullptr && pollTimer->isActive())
            pollTimer->stop();
        broadcastResetInProgress = false;
        broadcastResetPollTimerWasActive = false;
        broadcastResetIdleDeadlineMs = 0;
        broadcastResetResumeAtMs = 0;
        return;
    }

    const bool transportIdle = deviceBackend->IsTransportIdle(kDeviceSessionCount);
    if (!transportIdle && nowMs < broadcastResetIdleDeadlineMs)
        return;

    pollingSignalFeature.ResetScheduling();
    workflow.state.connectProbeBudget = 0;
    workflow.state.transientNoReplyBudget = 0;
    pollingSignalFeature.ResetStats();
    emitDataSentForCurrentOperation(trMain("Широковещательный сброс всех датчиков"), true);
    emitEndDataSendingForCurrentOperation();

    broadcastResetResumeAtMs = nowMs + kBroadcastResetPollHoldMs;
}


void MainWindow::timerOverflow()
{
    tryAutoReconnectPort();
    processBroadcastResetProgress();
    if (broadcastResetInProgress)
        return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (resetPollingResumeAtMs > 0)
    {
        if (nowMs < resetPollingResumeAtMs)
            return;
        resetPollingResumeAtMs = 0;
    }

    const int sessionIndex = kDedicatedDeviceSessionIndex;
    if (sessionIndex < 0 || sessionIndex >= static_cast<int>(sgitemArr.size()))
        return;

    const bool portOpen = deviceBackend->IsPortOpen();
    const int tabIndex = ui->tabWidget->currentIndex();

    auto settingsContext = makeSettingsTickContext(
        portOpen,
        tabIndex == Tabs::settingsTab,
        sessionIndex,
        settingsAddressCurrent);
    if (primarySettingsTab_ == nullptr || !primarySettingsTab_->ReadInProgress())
        pollEngineController.TickSettings(settingsContext);

    const bool pollingTabActive = tabIndex == Tabs::workModeTab || tabIndex == Tabs::calibrationTab;
    if (!pollingTabActive)
    {
        auto rangeContext = makeInactiveRangeTickContext(portOpen);
        pollEngineController.TickRange(rangeContext);
        return;
    }

    if (pollingTabEntryWarmupInProgress)
    {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if (!deviceBackend->IsTransportIdle(kDeviceSessionCount) &&
            nowMs < pollingTabEntryIdleDeadlineMs)
        {
            refreshActionButtonsState();
            return;
        }

        pollingTabEntryWarmupInProgress = false;
        pollingTabEntryIdleDeadlineMs = 0;
        utils::TraceLogger::Write("tabflow",
            QString("polling-tab-idle-ready tab=%1 base=%2")
                .arg(tabIndex)
                .arg(pollBaseAddressCurrent));
    }

    auto rangeContext = makeActiveRangeTickContext(portOpen, tabIndex);
    pollEngineController.TickRange(rangeContext);

    const qint64 tooltipNowMs = QDateTime::currentMSecsSinceEpoch();
    if (pollingSignalFeature.ConsumeTooltipRefreshDue(tooltipNowMs, kSignalTooltipRefreshIntervalMs))
    {
        pollingSignalFeature.RefreshTooltipsForCurrentRange(
            pollBaseAddressCurrent,
            activePollDeviceCount(),
            excluded);
        pollingSignalFeature.RefreshVisibleTooltipAtCursor(
            pollBaseAddressCurrent,
            activePollDeviceCount(),
            excluded);
    }
}

app::presentation::polling::PollEngineController::SettingsContext
MainWindow::makeSettingsTickContext(bool portOpen, bool settingsTabActive, int index, int addr)
{
    return app::presentation::polling::PollEngineController::SettingsContext{
        portOpen,
        settingsTabActive,
        index,
        addr,
        workflow,
        operationQueue,
        operationQueuePresenter,
        [this](int targetIndex) { return ensureExclusiveWriteWindow(targetIndex); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this](int sessionIndex, int targetAddr) {
            if (sessionIndex < 0 || sessionIndex >= static_cast<int>(sgitemArr.size()))
                return;

            app::presentation::settings::SettingsPresenter::Context context{
                *sgitemArr.at(sessionIndex),
                workflow,
                newSettings,
                newTCompSettings,
                writeTempCompAfterPrimary,
                sessionIndex,
                targetAddr,
                [this](bool success) { emitVerifyDataForCurrentOperation(success); },
                [this]() { pollingStatusFeature.SetResponseOk(); },
                [this]() { pollingStatusFeature.SetResponseNoReply(); },
                [this]() { pollingStatusFeature.SetResponseNA(); },
                [this]() { pollingStatusFeature.PulseTx(); },
                {},
                [](int) {},
                [this](const QString& text) { statusBarCoordinator.SetQuery(text); }
            };
            settingsPresenter.Tick(context);
        },
        [this]() { refreshActionButtonsState(); }
    };
}

app::presentation::polling::PollEngineController::RangeContext
MainWindow::makeInactiveRangeTickContext(bool portOpen)
{
    return app::presentation::polling::PollEngineController::RangeContext{
        portOpen,
        false,
        workflow,
        operationQueue,
        operationQueuePresenter,
        pollCadenceController,
        []() {},
        []() {},
        [this]() { refreshActionButtonsState(); }
    };
}

app::presentation::polling::PollEngineController::RangeContext
MainWindow::makeActiveRangeTickContext(bool portOpen, int tabIndex)
{
    const int activeDeviceCount = activePollDeviceCount();
    const int activeMaxIndex = activeDeviceCount - 1;
    workflow.normalizePollIndex(activeMaxIndex);
    const int addr = pollBaseAddressCurrent;
    auto* table = tabIndex == Tabs::workModeTab ? ui->workModeTableWidget : ui->calibrationTableWidget;

    return app::presentation::polling::PollEngineController::RangeContext{
        portOpen,
        true,
        workflow,
        operationQueue,
        operationQueuePresenter,
        pollCadenceController,
        [this, tabIndex, addr, table, activeDeviceCount, activeMaxIndex]() {
            pollingSignalFeature.ResetForNonPolledAddrs(addr, activeDeviceCount, excluded);
            app::presentation::polling::PollPresenter::Context context{
                workflow,
                pollCadenceController,
                excluded,
                activeDeviceCount,
                activeMaxIndex,
                addr,
                [this](int index) { return sessionStateAt(index); },
                [this, addr](int index) { sessionConnectAt(index, addr + index); },
                [this](int index) { sessionRequestDataAt(index); },
                [this](int index) { return sessionResultAt(index); },
                [this](int index) { return sessionCapabilitiesAt(index); },
                [this](int index) { return sessionIsDeprecatedProtocolAt(index); },
                [this]() { refreshActionButtonsState(); },
                [this]() {
                    pollingStatusFeature.SetPollingIdle(statusBarCoordinator, trMain("Опрос: ожидание"));
                    pollingStatusFeature.SetResponseNA();
                },
                [this](int index) {
                    return pollingVisualsFeature.CurrentState(
                               index,
                               excluded,
                               [this](int row) {
                                   return row >= 0 &&
                                          row < static_cast<int>(sgitemArr.size()) &&
                                          sgitemArr.at(row)->GetState().Connected;
                               },
                               [this](int row) {
                                   return row >= 0 &&
                                          row < static_cast<int>(sgitemArr.size()) &&
                                          sgitemArr.at(row)->IsDeprecatedProtocol();
                               })
                        .stale;
                },
                [this, addr, activeDeviceCount](int index) {
                    return pollingSignalFeature.ShouldDeferInRange(addr + index, addr, activeDeviceCount, excluded);
                },
                [this, addr](int index) { pollingSignalFeature.ConsumeDeferred(addr + index); },
                [this, table, addr](int index) {
                    pollingSignalFeature.OnScheduled(addr + index);
                    redrawPollingRows(table);
                },
                [this](int absoluteAddr) {
                    pollingStatusFeature.SetPollingExchangePending(statusBarCoordinator, absoluteAddr, "connect");
                },
                [this](int absoluteAddr) {
                    pollingSignalFeature.RecordRequestIssued(absoluteAddr);
                    pollingStatusFeature.SetPollingExchangePending(statusBarCoordinator, absoluteAddr, "request");
                },
                [this, tabIndex, addr, table](int index,
                                              const protocol::model::SgitemData& data,
                                              const device::DeviceCapabilities& caps,
                                              bool deprecated) {
                    handlePollingDataSuccess(tabIndex, addr, table, index, data, caps, deprecated);
                },
                [this, addr, table](int index) {
                    handlePollingNoReply(addr, table, index);
                },
                [this, addr, table](int index) { handlePollingNoReply(addr, table, index); },
                [this, tabIndex](int index) { handlePollingAfterResponse(tabIndex, index); }
            };
            pollPresenter.Tick(context);
        },
        [this, addr]() { handleRangeOperationMode(addr); },
        [this]() { refreshActionButtonsState(); }
    };
}

void MainWindow::aboutButton()
{
    AboutWindow* _about = new AboutWindow(this);
    _about->show();
}

void MainWindow::licenseButton()
{
    if(activate.IsRegistered())
    {
        LicenseWindow* _license = new LicenseWindow(this);
        _license->show();
    }
    else
    {
        EnteringKeyCode* _license = new EnteringKeyCode(this);
        _license->show();
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (pollTimer != nullptr)
        pollTimer->stop();
    pollingStatusFeature.ResetIoIndicators();

    operationQueue.Clear();

    deviceWindowsFeature.CloseAll();

    for (auto& sgitem : sgitemArr)
        sgitem->CloseProtocol();
    if (deviceBackend != nullptr && deviceBackend->IsPortOpen())
        deviceBackend->ClosePort();

    QMainWindow::closeEvent(event);
}
} // namespace app::ui



















