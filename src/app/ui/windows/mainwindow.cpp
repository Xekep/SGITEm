#include "app/ui/windows/mainwindow.h"
#include "utils/tracelogger.h"
#include "ui_mainwindow.h"
#include "app/ui/windowchrome.h"
#include "app/ui/widgets/linkqualitybarwidget.h"
#include "app/core/accesskeys.h"
#include "build_version.h"
#include <QCoreApplication>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QFontMetrics>
#include <QStatusBar>
#include <QHBoxLayout>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QDateTime>
#include <algorithm>
#include <QSignalBlocker>
#include <QScopedValueRollback>

namespace app::ui
{
app::core::Activate& activate = app::core::Activate::Instance();
namespace
{
QString trMain(const char* sourceText)
{
    return QCoreApplication::translate("MainWindow", sourceText);
}

widgets::LinkQualityBarWidget* ensureLinkQualityBarWidget(QTableWidget* table, int row, int column)
{
    if (table == nullptr || row < 0 || column < 0)
        return nullptr;

    if (auto* existing = dynamic_cast<widgets::LinkQualityBarWidget*>(table->cellWidget(row, column)))
        return existing;

    auto* widget = new widgets::LinkQualityBarWidget(table);
    table->setCellWidget(row, column, widget);
    return widget;
}

void removeLinkQualityBarWidget(QTableWidget* table, int row, int column)
{
    if (table == nullptr || row < 0 || column < 0)
        return;
    if (QWidget* widget = table->cellWidget(row, column))
    {
        table->removeCellWidget(row, column);
        widget->deleteLater();
    }
}

QColor resolveRowBackgroundColor(QTableWidget* table, int row, int signalColumn)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return {};

    for (int column = 0; column < table->columnCount(); ++column)
    {
        if (column == signalColumn || table->cellWidget(row, column) != nullptr)
            continue;
        auto* item = table->item(row, column);
        if (item == nullptr)
            continue;
        const QBrush brush = item->background();
        if (brush.style() == Qt::NoBrush)
            continue;
        const QColor color = brush.color();
        if (color.isValid())
            return color;
    }
    return {};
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
    return value == UiDeviceClass::Industrial ? trMain("РџСЂРѕРјС‹С€Р»РµРЅРЅС‹Р№") : trMain("Р‘С‹С‚РѕРІРѕР№");
}

QString toLabel(UiSensorType value)
{
    return value == UiSensorType::CO ? "CO" : "CH4";
}

QString toLabel(UiValveMode value)
{
    return value == UiValveMode::WithoutValve ? trMain("Р‘РµР· РєР»Р°РїР°РЅР°") : trMain("РЎ РєР»Р°РїР°РЅРѕРј");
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
    primaryReadButtonText = ui->readSettingsButton == nullptr ? QString() : ui->readSettingsButton->text();
    lastTabIndex = ui->tabWidget->currentIndex();
    windowchrome::applyNoMaximizeButtons(this, true);

    deviceBackend = std::make_unique<device::DeviceBackend>();
    for (int i = 0; i < kDeviceSessionCount; i++)
        sgitemArr.push_back(std::make_unique<device::ThreadedDeviceSession>(*deviceBackend, i));
    noReplyRows.fill(false, kWorkDeviceCount);
    stalePollingRows.fill(false, kWorkDeviceCount);
    preservedPollingRowVisuals.fill(false, kWorkDeviceCount);
    preservedPollingRowStates.resize(kWorkDeviceCount);
    pollingProbeScheduler.ResetAll();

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
            QStringList() << trMain("РўРёРї") << trMain("Р—Р°РІРѕРґСЃРєРѕР№ N") << trMain("РќР°РїСЂСЏР¶РµРЅРёРµ") << trMain("РљРѕРЅС†РµРЅС‚СЂР°С†РёСЏ") << trMain("РўРµРјРї.") << trMain("РџРѕСЂРѕРіРё") << trMain("РЎРІСЏР·СЊ"));
    }

    ensureSignalColumn();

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
        trMain("РљР»РёРє: РІРєР»СЋС‡РёС‚СЊ/РёСЃРєР»СЋС‡РёС‚СЊ СЃС‚СЂРѕРєСѓ РёР· РѕРїСЂРѕСЃР°. РџСЂРѕС‚СЏР¶РєР° Р›РљРњ: РёСЃРєР»СЋС‡РёС‚СЊ РґРёР°РїР°Р·РѕРЅ. РџСЂРѕС‚СЏР¶РєР° РџРљРњ: РІРєР»СЋС‡РёС‚СЊ РґРёР°РїР°Р·РѕРЅ.");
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
        trMain("Р”РІРѕР№РЅРѕР№ РєР»РёРє РїРѕ Р·Р°РіРѕР»РѕРІРєСѓ: СЃРєСЂС‹С‚СЊ/РїРѕРєР°Р·Р°С‚СЊ РЅРµРѕРїСЂРѕСЃРЅС‹Рµ СЃС‚СЂРѕРєРё.");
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
    ui->calibrateSelectedButton->setText(trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ"));
    ui->calibrateSelectedButton->setToolTip(trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ РґР°С‚С‡РёРєРё С‚РµРєСѓС‰РёРј РџР“РЎ"));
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

    if (primarySensorCombo != nullptr && primarySensorCombo->currentIndex() < 0)
        primarySensorCombo->setCurrentIndex(0);
    typeGasDetector();
    verifyTempCompTab();
}


void MainWindow::registered()
{
    ui->tabWidget->blockSignals(true);
    ui->tabWidget->clear();
    ui->tabWidget->insertTab(Tabs::workModeTab, workTab, trMain("Р Р°Р±РѕС‡РёР№ СЂРµР¶РёРј"));
    ui->tabWidget->insertTab(Tabs::settingsTab, settTab, trMain("РџРµСЂРІРёС‡РЅС‹Рµ РЅР°СЃС‚СЂРѕР№РєРё"));
    ui->tabWidget->insertTab(Tabs::calibrationTab,
                            activate.HasAccess(app::core::access_keys::kCalibration) ? calibTab : new QWidget(), trMain("Р“СЂР°РґСѓРёСЂРѕРІРєР°"));
    ui->tabWidget->setTabEnabled(Tabs::calibrationTab, activate.HasAccess(app::core::access_keys::kCalibration));

    const bool registeredUser = activate.IsRegistered();
    ui->lifeCounterSpinBox->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->lifeCounterLabel->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->defaultLifeButton->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kLifeCounter));
    ui->resetCheckBox->setVisible(registeredUser && activate.HasAccess(app::core::access_keys::kCalibration) && activate.HasAccess(app::core::access_keys::kTempComp));


    ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
    ui->tabWidget->blockSignals(false);

    if (primarySettingsUnifiedTable != nullptr)
    {
        syncPrimarySettingsUnifiedFromLegacy();
        verifyTempCompTab();
        settingsTabChanged();
    }
}

void MainWindow::workTableMenu(QPoint pos)
{
    QTableWidget* table = ui->workModeTableWidget;
    const auto row = resolveTableRowFromContextMenuPos(table, pos);
    if (!row.has_value())
        return;

    showWorkContextMenuForRow(*row, table, pos);
}

void MainWindow::calibrationTableMenu(QPoint pos)
{
    QTableWidget* table = ui->calibrationTableWidget;
    const auto row = resolveTableRowFromContextMenuPos(table, pos);
    if (!row.has_value())
        return;

    showCalibrationContextMenuForRow(*row, table, pos);
}

std::optional<int> MainWindow::resolveTableRowFromContextMenuPos(QTableWidget* table,
                                                                 const QPoint& pos) const
{
    if (table == nullptr)
        return std::nullopt;

    int row = table->rowAt(pos.y());
    if (row < 0)
    {
        auto* item = table->itemAt(pos);
        if (item == nullptr)
            return std::nullopt;
        row = item->row();
    }

    if (row < 0 || row >= static_cast<int>(sgitemArr.size()))
        return std::nullopt;

    return row;
}

void MainWindow::showWorkContextMenuForRow(int row, QTableWidget* table, const QPoint& pos)
{
    app::ui::controllers::WorkMenuController::Context context;
    context.row = row;
    context.pollBaseAddress = pollBaseAddressCurrent;
    context.table = table;
    context.pos = pos;
    context.parent = this;
    context.canShowTempCompChart = activate.HasAccess(app::core::access_keys::kTempComp);
    context.canShowSystemInfo = activate.HasAccess(app::core::access_keys::kSystemInfo);
    context.isExcluded = [this](int index) { return excluded.contains(index); };
    context.isConnected = [this](int index) { return sgitemArr.at(index)->GetState().Connected; };
    context.serialAt = [this](int index) -> std::optional<uint> {
        auto data = sgitemArr.at(index)->Result();
        if (data == nullptr)
            return std::nullopt;
        return data->Snum;
    };
    context.onShowTempCompChart = [this](int targetRow) { showTempCompChartForRow(targetRow); };
    context.onShowSystemInfo = [this](int targetRow) { openSystemInfoWindowForRow(targetRow); };
    context.onResetDevice = [this](uint addr) { resetDeviceMenu(addr); };
    workMenuController.Handle(context);
}

void MainWindow::showCalibrationContextMenuForRow(int row, QTableWidget* table, const QPoint& pos)
{
    app::ui::controllers::CalibrationMenuController::Context context;
    context.row = row;
    context.pollBaseAddress = pollBaseAddressCurrent;
    context.table = table;
    context.pos = pos;
    context.parent = this;
    context.currentGasMix = currentGasMix;
    context.gasMix2Value = GasMixTable::GasMix2;
    context.gasMix3Value = GasMixTable::GasMix3;
    context.coSensorTypeFlag = FLAG_CO_TYPE;
    context.canShowSystemInfo = activate.HasAccess(app::core::access_keys::kSystemInfo);
    context.isExcluded = [this](int index) { return excluded.contains(index); };
    context.isConnected = [this](int index) { return sgitemArr.at(index)->GetState().Connected; };
    context.ensureRowSelected = [table](int targetRow) {
        if (!table->selectionModel()->isRowSelected(targetRow, QModelIndex()))
        {
            table->clearSelection();
            table->selectRow(targetRow);
        }
    };
    context.serialAt = [this](int index) -> std::optional<uint> {
        auto data = sgitemArr.at(index)->Result();
        if (data == nullptr)
            return std::nullopt;
        return data->Snum;
    };
    context.sensorTypeAt = [this](int index) -> std::optional<int> {
        auto data = sgitemArr.at(index)->Result();
        if (data == nullptr)
            return std::nullopt;
        return static_cast<int>(data->Type.SensorType);
    };
    context.onCalibrateCurrentPgs = [this, row]() {
        if (row < 0 || row >= activePollDeviceCount() || row >= static_cast<int>(sgitemArr.size()))
            return;
        if (!isCalibrationEligibleRow(row))
            return;
        const int operationId = allocateUiOperationId();
        workflow.resetWriteCalibState();
        enqueueOperation(app::workflow::Mode::WriteCalib, static_cast<uint32_t>(row), operationId);
        LoadingWindow* loading = new LoadingWindow(operationId, this);
        loading->show();
    };
    context.onResetCalibration = [this](uint absoluteAddr) { resetCalibrationMenu(absoluteAddr); };
    context.onShowSystemInfo = [this](int targetRow) { openSystemInfoWindowForRow(targetRow); };
    context.onResetDevice = [this](uint addr) { resetDeviceMenu(addr); };
    calibrationMenuController.Handle(context);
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
    this->setWindowTitle(QString(trMain("РќР°СЃС‚СЂРѕР№РєР° Рё РіСЂР°РґСѓРёСЂРѕРІРєР° РЎР“РРўР­Рј - [Р’РµСЂСЃРёСЏ %1.%2.%3 РЎР±РѕСЂРєР° %4]%5"))
                         .arg(VERSION_MAJOR)
                         .arg(VERSION_MINOR)
                         .arg(VERSION_MICRO)
                         .arg(VERSION_BUILD)
                         .arg(debugSuffix));

    statusQueryLabel = new QLabel();
    statusQueryLabel->setMinimumWidth(220);
    statusResponseLabel = new QLabel();
    statusResponseLabel->setVisible(false);
    statusResponseLabel->setFixedWidth(0);
    statusPortLabel = new QLabel();
    statusPortLabel->setMinimumWidth(80);
    statusIoWidget = new QWidget();
    statusRxIndicator = new app::core::LedIndicator(statusIoWidget);
    statusTxIndicator = new app::core::LedIndicator(statusIoWidget);
    statusRxIndicator->setToolTip("RX");
    statusTxIndicator->setToolTip("TX");
    statusRxIndicator->setOnColor(QColor(46, 184, 255));
    statusRxIndicator->setOffColor(QColor(kStatusIndicatorOffGray, kStatusIndicatorOffGray, kStatusIndicatorOffGray));
    statusTxIndicator->setOnColor(QColor(255, 170, 46));
    statusTxIndicator->setOffColor(QColor(kStatusIndicatorOffGray, kStatusIndicatorOffGray, kStatusIndicatorOffGray));
    statusRxIndicator->setLedSize(kStatusIndicatorLedSizePx);
    statusTxIndicator->setLedSize(kStatusIndicatorLedSizePx);
    statusRxIndicator->setFixedWidth(kStatusIndicatorWidthPx);
    statusTxIndicator->setFixedWidth(kStatusIndicatorWidthPx);
    statusRxIndicator->setState(false);
    statusTxIndicator->setState(false);
    statusRxLastActivityMs = 0;
    statusTxLastActivityMs = 0;
    statusIoBlinkPhase = false;
    QHBoxLayout* indicatorsLayout = new QHBoxLayout(statusIoWidget);
    indicatorsLayout->setContentsMargins(6, 0, 2, 0);
    indicatorsLayout->setSpacing(4);
    indicatorsLayout->addWidget(statusTxIndicator);
    indicatorsLayout->addWidget(statusRxIndicator);
    statusIoWidget->setVisible(false);
    statusIoBlinkTimer = new QTimer(this);
    statusIoBlinkTimer->setInterval(kStatusIoBlinkIntervalMs);
    connect(statusIoBlinkTimer, &QTimer::timeout, this, [this]() { updateStatusIoIndicators(true); });
    statusIoBlinkTimer->start();
    QWidget * widget = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(8);
    layout->addWidget(statusIoWidget, 0, Qt::AlignCenter);
    layout->addWidget(statusQueryLabel, 0, Qt::AlignCenter);
    layout->addWidget(statusPortLabel, 0, Qt::AlignCenter);
    ui->statusBar->addWidget(widget, 1);
    statusQueryLabel->setTextFormat(Qt::RichText);
    statusBarCoordinator.Bind(statusQueryLabel, statusResponseLabel, statusPortLabel);
    setResponseNA();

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
    if (addressControlPanel != nullptr || ui->tabWidget == nullptr)
        return;

    addressControlPanel = new QWidget(ui->tabWidget);
    auto* rootLayout = new QHBoxLayout(addressControlPanel);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    addressControlStack = new QStackedWidget(addressControlPanel);
    rootLayout->addWidget(addressControlStack);

    // Settings tab: single address.
    auto* settingsPage = new QWidget(addressControlStack);
    auto* settingsLayout = new QHBoxLayout(settingsPage);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    settingsLayout->setSpacing(6);
    addressControlSettingsLabel = new QLabel(trMain("РђРґСЂРµСЃ РЅР°СЃС‚СЂР°РёРІР°РµРјРѕРіРѕ РїСЂРёР±РѕСЂР°:"), settingsPage);
    addressControlSettingsSpin = new QSpinBox(settingsPage);
    addressControlSettingsSpin->setRange(0, 247);
    addressControlSettingsSpin->setMinimumWidth(74);
    settingsLayout->addWidget(addressControlSettingsLabel);
    settingsLayout->addWidget(addressControlSettingsSpin);
    addressControlStack->addWidget(settingsPage);

    // Polling tabs: range and sliding window.
    auto* pollPage = new QWidget(addressControlStack);
    auto* pollLayout = new QHBoxLayout(pollPage);
    pollLayout->setContentsMargins(0, 0, 0, 0);
    pollLayout->setSpacing(6);
    addressControlPollLabel = new QLabel(trMain("РљРѕР»-РІРѕ РѕРїСЂР°С€РёРІР°РµРјС‹С…:"), pollPage);
    addressControlPollSpin = new QSpinBox(pollPage);
    addressControlPollSpin->setRange(1, 247);
    addressControlPollSpin->setMinimumWidth(74);
    addressControlPollSpin->setToolTip(QString());
    addressControlRangeLabel = new QLabel(trMain("Р”РёР°РїР°Р·РѕРЅ РѕРїСЂРѕСЃР°: 1-12"), pollPage);
    addressControlLeftButton = new QPushButton("<", pollPage);
    addressControlRightButton = new QPushButton(">", pollPage);
    addressControlLeftButton->setFixedWidth(28);
    addressControlRightButton->setFixedWidth(28);
    pollLayout->addWidget(addressControlPollLabel);
    pollLayout->addWidget(addressControlPollSpin);
    pollLayout->addWidget(addressControlRangeLabel);
    pollLayout->addWidget(addressControlLeftButton);
    pollLayout->addWidget(addressControlRightButton);
    addressControlStack->addWidget(pollPage);

    ui->tabWidget->setCornerWidget(addressControlPanel, Qt::TopRightCorner);

    connect(addressControlSettingsSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (addressControlSyncInProgress)
            return;
        settingsAddressCurrent = value;
        addrSpinChanged2(value);
    });

    connect(addressControlPollSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (addressControlSyncInProgress)
        {
            return;
        }

        const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
        pollDeviceCountCurrent = std::clamp(value, 1, maxCount);
        const int maxBase = std::max(1, 247 - (pollDeviceCountCurrent - 1));
        if (pollBaseAddressCurrent > maxBase)
            pollBaseAddressCurrent = maxBase;
        for (auto& sgitem : sgitemArr)
            sgitem->Disconnect();
        applyPolledDeviceCountToTables();
        syncOpenSystemInfoWindowsForActiveRange();
        refreshAddressControlPanel();
    });

    connect(addressControlLeftButton, &QPushButton::clicked, this, [this]() {
        const int activeCount = activePollDeviceCount();
        const int minBase = 1;
        const int maxBase = std::max(1, 247 - (activeCount - 1));
        pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent - 1, minBase, maxBase);
        addrSpinChanged(pollBaseAddressCurrent);
    });

    connect(addressControlRightButton, &QPushButton::clicked, this, [this]() {
        const int activeCount = activePollDeviceCount();
        const int minBase = 1;
        const int maxBase = std::max(1, 247 - (activeCount - 1));
        pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent + 1, minBase, maxBase);
        addrSpinChanged(pollBaseAddressCurrent);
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

        if (row >= count && row < noReplyRows.size())
            noReplyRows[row] = false;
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
    const int activeCount = activePollDeviceCount();
    const auto applyFor = [this, activeCount](QTableWidget* table) {
        if (table == nullptr)
            return;

        for (int row = 0; row < table->rowCount(); ++row)
        {
            const bool hiddenByRange = row >= activeCount;
            const bool hiddenByExcluded = hideExcludedRowsInTables && row < activeCount && excluded.contains(row);
            table->setRowHidden(row, hiddenByRange || hiddenByExcluded);
        }
    };

    applyFor(ui->workModeTableWidget);
    applyFor(ui->calibrationTableWidget);
}

void MainWindow::toggleHideExcludedRowsInTables()
{
    hideExcludedRowsInTables = !hideExcludedRowsInTables;
    applyPollingRowVisibility();

    statusBarCoordinator.SetQuery(
        hideExcludedRowsInTables
            ? trMain("РќРµРѕРїСЂРѕСЃРЅС‹Рµ СЃС‚СЂРѕРєРё СЃРєСЂС‹С‚С‹")
            : trMain("РќРµРѕРїСЂРѕСЃРЅС‹Рµ СЃС‚СЂРѕРєРё РїРѕРєР°Р·Р°РЅС‹"));
}

void MainWindow::refreshAddressControlPanel()
{
    if (addressControlStack == nullptr ||
        addressControlSettingsSpin == nullptr ||
        addressControlPollSpin == nullptr ||
        addressControlRangeLabel == nullptr)
    {
        return;
    }

    QSignalBlocker lockSettings(addressControlSettingsSpin);
    QSignalBlocker lockPoll(addressControlPollSpin);
    QScopedValueRollback<bool> guard(addressControlSyncInProgress, true);

    const int tabIndex = ui->tabWidget->currentIndex();
    const bool settingsMode = tabIndex == Tabs::settingsTab;
    addressControlStack->setCurrentIndex(settingsMode ? 0 : 1);
    if (addressControlSettingsLabel != nullptr)
        addressControlSettingsLabel->setText(trMain("РђРґСЂРµСЃ РЅР°СЃС‚СЂР°РёРІР°РµРјРѕРіРѕ РїСЂРёР±РѕСЂР°:"));
    if (addressControlPollLabel != nullptr)
        addressControlPollLabel->setText(trMain("РљРѕР»-РІРѕ РѕРїСЂР°С€РёРІР°РµРјС‹С…:"));

    addressControlSettingsSpin->setRange(0, 247);
    addressControlSettingsSpin->setValue(settingsAddressCurrent);

    const int activeCount = activePollDeviceCount();
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    const int maxBase = std::max(1, 247 - (activeCount - 1));
    addressControlPollSpin->setRange(1, maxCount);
    addressControlPollSpin->setValue(activeCount);
    pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent, 1, maxBase);
    const int pollEnd = pollBaseAddressCurrent + activeCount - 1;
    addressControlRangeLabel->setText(QString(trMain("Р”РёР°РїР°Р·РѕРЅ РѕРїСЂРѕСЃР°: %1-%2"))
                                          .arg(pollBaseAddressCurrent)
                                          .arg(pollEnd));
    addressControlRangeLabel->setToolTip(QString(trMain("РўРµРєСѓС‰РёР№ РґРёР°РїР°Р·РѕРЅ: %1-%2"))
                                             .arg(pollBaseAddressCurrent)
                                             .arg(pollEnd));

    const bool pollMode = tabIndex == Tabs::workModeTab || tabIndex == Tabs::calibrationTab;
    addressControlLeftButton->setEnabled(pollMode && pollBaseAddressCurrent > 1);
    addressControlRightButton->setEnabled(pollMode && pollBaseAddressCurrent < maxBase);
}

void MainWindow::setupWorkModeTabLayout()
{
    if (ui->workModeTab == nullptr || ui->workModeTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->workModeTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* workGroup = new QGroupBox(trMain("Р Р°Р±РѕС‡РёР№ СЂРµР¶РёРј"), ui->workModeTab);
    auto* workGroupLayout = new QVBoxLayout(workGroup);
    workGroupLayout->setContentsMargins(6, 6, 6, 6);
    workGroupLayout->setSpacing(4);

    auto* topRow = new QWidget(workGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(6);
    topLayout->addWidget(ui->workToolbarContainer, 1);

    workGroupLayout->addWidget(topRow, 0);
    workGroupLayout->addWidget(ui->workModeTableWidget, 1);
    tabLayout->addWidget(workGroup, 1);
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    if (ui->primarySettingsTab == nullptr || ui->primarySettingsTab->layout() != nullptr)
        return;

    buildPrimarySettingsUnifiedTable();

    auto* tabLayout = new QVBoxLayout(ui->primarySettingsTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* primaryGroup = new QGroupBox(trMain("РџРµСЂРІРёС‡РЅС‹Рµ РЅР°СЃС‚СЂРѕР№РєРё"), ui->primarySettingsTab);
    auto* primaryGroupLayout = new QVBoxLayout(primaryGroup);
    primaryGroupLayout->setContentsMargins(6, 6, 6, 6);
    primaryGroupLayout->setSpacing(4);

    auto* topRowWidget = new QWidget(primaryGroup);
    auto* topRowLayout = new QHBoxLayout(topRowWidget);
    topRowLayout->setContentsMargins(0, 0, 0, 0);
    topRowLayout->setSpacing(6);

    topRowLayout->addWidget(ui->primaryAddressRowContainer, 1);
    primaryGroupLayout->addWidget(topRowWidget, 0);
    primaryGroupLayout->addWidget(primarySettingsUnifiedTable, 1);
    primaryGroupLayout->addWidget(ui->primaryResetOptionsContainer, 0);

    tabLayout->addWidget(primaryGroup, 1);
    tabLayout->addWidget(ui->primaryActionButtonsContainer, 0);

    ui->primaryActionButtonsContainer->setMinimumHeight(0);
    ui->readSettingsButton->setMinimumHeight(0);
    ui->writeSettingsButton->setMinimumHeight(0);
    ui->defaultLifeButton->setMinimumHeight(0);
    ui->horizontalLayout_4->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_4->setSpacing(4);

    syncPrimarySettingsUnifiedFromLegacy();
}

void MainWindow::buildPrimarySettingsUnifiedTable()
{
    if (primarySettingsUnifiedTable == nullptr)
    {
        primarySettingsUnifiedTable = new QTableWidget(kPrimaryRowCount, 2, ui->primarySettingsTab);
        primarySettingsUnifiedTable->setObjectName("primarySettingsUnifiedTable");
    }
    if (primarySettingsUnifiedTable->columnCount() != 2 || primarySettingsUnifiedTable->rowCount() != kPrimaryRowCount)
    {
        primarySettingsUnifiedTable->setRowCount(kPrimaryRowCount);
        primarySettingsUnifiedTable->setColumnCount(2);
    }
    primarySettingsUnifiedTable->setStyleSheet(
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }");
    primarySettingsUnifiedTable->setAlternatingRowColors(true);
    primarySettingsUnifiedTable->verticalHeader()->setVisible(false);
    primarySettingsUnifiedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    primarySettingsUnifiedTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    primarySettingsUnifiedTable->setColumnWidth(1, 190);
    primarySettingsUnifiedTable->setEditTriggers(QAbstractItemView::AllEditTriggers);
    primarySettingsUnifiedTable->setSelectionMode(QAbstractItemView::SingleSelection);
    primarySettingsUnifiedTable->setSelectionBehavior(QAbstractItemView::SelectItems);
    primarySettingsUnifiedTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    primarySettingsUnifiedTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    primarySettingsUnifiedTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    primarySettingsUnifiedTable->verticalHeader()->setDefaultSectionSize(29);
    primarySettingsUnifiedTable->setHorizontalHeaderLabels(QStringList() << trMain("РџР°СЂР°РјРµС‚СЂ") << trMain("Р—РЅР°С‡РµРЅРёРµ"));

    const QStringList labels = {
        trMain("Р’РµСЂСЃРёСЏ РџРћ"),
        trMain("РЎРµС‚РµРІРѕР№ РЅРѕРјРµСЂ"),
        trMain("Р—Р°РІРѕРґСЃРєРѕР№ РЅРѕРјРµСЂ"),
        trMain("РџРѕСЂРѕРі 1"),
        trMain("РџРѕСЂРѕРі 2"),
        trMain("РџРµСЂРµРіСЂСѓР·РєР°"),
        trMain("РљР»Р°СЃСЃ РїСЂРёР±РѕСЂР°"),
        trMain("РўРёРї РїСЂРёР±РѕСЂР°"),
        trMain("Р Р°Р±РѕС‚Р° СЃ РєР»Р°РїР°РЅРѕРј"),
        trMain("РўРµРјРї. РїРѕСЂРѕРі 1"),
        trMain("РўРµРјРї. РїРѕСЂРѕРі 2"),
        trMain("РўРљ С‚РµРјРї. 1"),
        trMain("РўРљ С‚РµРјРї. 2"),
        trMain("РўРљ С‚РµРјРї. 3"),
        trMain("РўРљ РєРѕСЌС„С„. 1"),
        trMain("РўРљ РєРѕСЌС„С„. 2"),
        trMain("РўРљ РєРѕСЌС„С„. 3"),
        trMain("РўРљ РєРѕСЌС„С„. 4")
    };

    for (int row = 0; row < labels.size(); ++row)
    {
        auto* nameItem = new QTableWidgetItem(labels[row]);
        nameItem->setFlags((nameItem->flags() | Qt::ItemIsEnabled) & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        primarySettingsUnifiedTable->setItem(row, 0, nameItem);

        auto* valueItem = new QTableWidgetItem();
        valueItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        primarySettingsUnifiedTable->setItem(row, 1, valueItem);
    }

    auto* versionNameItem = primarySettingsUnifiedTable->item(kPrimaryRowVersion, 0);
    auto* versionValueItem = primarySettingsUnifiedTable->item(kPrimaryRowVersion, 1);
    if (versionNameItem != nullptr)
    {
        versionNameItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionNameItem->setFlags(versionNameItem->flags() & ~Qt::ItemIsSelectable);
    }
    if (versionValueItem != nullptr)
    {
        versionValueItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionValueItem->setBackground(QBrush(QColor(240, 240, 240)));
        versionValueItem->setFlags(versionValueItem->flags() & ~(Qt::ItemIsEditable | Qt::ItemIsSelectable | Qt::ItemIsEnabled));
    }

    primaryAddrSpin = new QSpinBox(primarySettingsUnifiedTable);
    primaryAddrSpin->setRange(1, 247);
    primaryAddrSpin->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    primaryAddrSpin->setAlignment(Qt::AlignRight);
    primaryAddrSpin->setFrame(false);
    primaryAddrSpin->setKeyboardTracking(false);
    primaryAddrSpin->setMinimumWidth(170);
    primaryAddrSpin->setStyleSheet(
        QString("QSpinBox::up-button, QSpinBox::down-button { width: %1px; }")
            .arg(kPrimarySpinButtonWidthPx));
    primaryAddrSpin->installEventFilter(this);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowAddress, 1, primaryAddrSpin);
    primaryAddrSpinLastValue = primaryAddrSpin->value();
    connect(primaryAddrSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primaryAddrSpinLastValue;
        primaryAddrSpinLastValue = value;
        if (!primarySpinPairSyncInProgress &&
            primaryAddrSpinSyncArmed &&
            (delta == 1 || delta == -1) &&
            primarySerialSpin != nullptr)
        {
            primarySpinPairSyncInProgress = true;
            const int serialValue = primarySerialSpin->value();
            const int bounded = std::clamp(serialValue + delta, primarySerialSpin->minimum(), primarySerialSpin->maximum());
            primarySerialSpin->setValue(bounded);
            primarySpinPairSyncInProgress = false;
        }

        auto* item = primarySettingsUnifiedTable->item(kPrimaryRowAddress, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        syncPrimarySettingsLegacyFromUnified(kPrimaryRowAddress);
        settingsTabChanged();
    });

    primarySerialSpin = new QSpinBox(primarySettingsUnifiedTable);
    primarySerialSpin->setRange(1, 65535);
    primarySerialSpin->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    primarySerialSpin->setAlignment(Qt::AlignRight);
    primarySerialSpin->setFrame(false);
    primarySerialSpin->setKeyboardTracking(false);
    primarySerialSpin->setMinimumWidth(170);
    primarySerialSpin->setStyleSheet(
        QString("QSpinBox::up-button, QSpinBox::down-button { width: %1px; }")
            .arg(kPrimarySpinButtonWidthPx));
    primarySerialSpin->installEventFilter(this);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowSerial, 1, primarySerialSpin);
    primarySerialSpinLastValue = primarySerialSpin->value();
    connect(primarySerialSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primarySerialSpinLastValue;
        primarySerialSpinLastValue = value;
        if (!primarySpinPairSyncInProgress &&
            primarySerialSpinSyncArmed &&
            (delta == 1 || delta == -1) &&
            primaryAddrSpin != nullptr)
        {
            primarySpinPairSyncInProgress = true;
            const int addrValue = primaryAddrSpin->value();
            const int bounded = std::clamp(addrValue + delta, primaryAddrSpin->minimum(), primaryAddrSpin->maximum());
            primaryAddrSpin->setValue(bounded);
            primarySpinPairSyncInProgress = false;
        }

        auto* item = primarySettingsUnifiedTable->item(kPrimaryRowSerial, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        syncPrimarySettingsLegacyFromUnified(kPrimaryRowSerial);
        settingsTabChanged();
    });

    primaryClassCombo = new QComboBox(primarySettingsUnifiedTable);
    primaryClassCombo->addItem(trMain("Р‘С‹С‚РѕРІРѕР№"), static_cast<int>(UiDeviceClass::Domestic));
    primaryClassCombo->addItem(trMain("РџСЂРѕРјС‹С€Р»РµРЅРЅС‹Р№"), static_cast<int>(UiDeviceClass::Industrial));
    primaryClassCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowDeviceClass, 1, primaryClassCombo);
    connect(primaryClassCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        Q_UNUSED(index)
        settingsTabChanged();
    });

    primarySensorCombo = new QComboBox(primarySettingsUnifiedTable);
    primarySensorCombo->addItem("CH4", static_cast<int>(UiSensorType::CH4));
    primarySensorCombo->addItem("CO", static_cast<int>(UiSensorType::CO));
    primarySensorCombo->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    primarySensorCombo->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);
    primarySensorCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowSensorType, 1, primarySensorCombo);
    connect(primarySensorCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        Q_UNUSED(index)
        applyPrimarySensorVisuals();
        typeGasDetector();
        settingsTabChanged();
    });

    primaryValveCombo = new QComboBox(primarySettingsUnifiedTable);
    primaryValveCombo->addItem(trMain("РЎ РєР»Р°РїР°РЅРѕРј"), static_cast<int>(UiValveMode::WithValve));
    primaryValveCombo->addItem(trMain("Р‘РµР· РєР»Р°РїР°РЅР°"), static_cast<int>(UiValveMode::WithoutValve));
    primaryValveCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowValveMode, 1, primaryValveCombo);
    connect(primaryValveCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        Q_UNUSED(index)
        settingsTabChanged();
    });

    connect(primarySettingsUnifiedTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int column) {
        Q_UNUSED(column)
        if (primarySettingsUnifiedTable == nullptr || primarySettingsSyncInProgress || primarySettingsUnifiedTable->isRowHidden(row))
            return;

        auto cycleCombo = [](QComboBox* combo) {
            if (combo == nullptr || combo->count() < 2)
                return;
            combo->setCurrentIndex((combo->currentIndex() + 1) % combo->count());
        };

        if (row == kPrimaryRowDeviceClass)
            cycleCombo(primaryClassCombo);
        else if (row == kPrimaryRowSensorType)
            cycleCombo(primarySensorCombo);
        else if (row == kPrimaryRowValveMode)
            cycleCombo(primaryValveCombo);
        else if (row == kPrimaryRowThreshold1 || row == kPrimaryRowThreshold2 || row == kPrimaryRowOverload)
        {
            // Fill default concentration thresholds for the currently selected sensor type.
            typeGasDetector();
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowThreshold1);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowThreshold2);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowOverload);
            verifyTempCompTab();
            settingsTabChanged();
        }
        else if (row >= kPrimaryRowTempThreshold1 && row <= kPrimaryRowTempThreshold2)
        {
            auto setPrimary = [this](int targetRow, const QString& value) {
                auto* item = primarySettingsUnifiedTable->item(targetRow, 1);
                if (item != nullptr)
                    item->setText(value);
            };

            setPrimary(kPrimaryRowTempThreshold1, QString::number(40));
            setPrimary(kPrimaryRowTempThreshold2, QString::number(70));

            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTempThreshold1);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTempThreshold2);
            verifyTempCompTab();
            settingsTabChanged();
        }
        else if (row >= kPrimaryRowTCompTemp1 && row <= kPrimaryRowTCompCoeff4)
        {
            auto setPrimary = [this](int targetRow, const QString& value) {
                auto* item = primarySettingsUnifiedTable->item(targetRow, 1);
                if (item != nullptr)
                    item->setText(value);
            };

            setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
            setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
            setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
            setPrimary(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));

            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompTemp1);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompTemp2);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompTemp3);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompCoeff1);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompCoeff2);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompCoeff3);
            syncPrimarySettingsLegacyFromUnified(kPrimaryRowTCompCoeff4);
            verifyTempCompTab();
            settingsTabChanged();
        }
    });

    connect(primarySettingsUnifiedTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (item == nullptr || primarySettingsSyncInProgress || item->column() != 1)
            return;
        if (item->row() <= kPrimaryRowSerial)
            return;
        if (item->row() >= kPrimaryRowDeviceClass && item->row() <= kPrimaryRowValveMode)
            return;
        syncPrimarySettingsLegacyFromUnified(item->row());
        settingsTabChanged();
    });

    primarySettingsUnifiedTable->setMinimumHeight(380);
    ensurePrimaryReadOverlay();
}

void MainWindow::ensurePrimaryReadOverlay()
{
    if (primarySettingsUnifiedTable == nullptr)
        return;

    auto* viewport = primarySettingsUnifiedTable->viewport();
    if (viewport == nullptr)
        return;

    if (primaryReadOverlay == nullptr)
    {
        primaryReadOverlay = new QWidget(viewport);
        primaryReadOverlay->setObjectName("primaryReadOverlay");
        primaryReadOverlay->setStyleSheet("background-color: rgba(255, 255, 255, 196);");
        primaryReadOverlay->setCursor(Qt::BusyCursor);

        auto* layout = new QVBoxLayout(primaryReadOverlay);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->addStretch(1);

        primaryReadOverlayLabel = new QLabel(primaryReadOverlay);
        primaryReadOverlayLabel->setAlignment(Qt::AlignCenter);
        QFont overlayFont = primaryReadOverlayLabel->font();
        overlayFont.setBold(true);
        overlayFont.setPointSize(std::max(overlayFont.pointSize(), 11));
        primaryReadOverlayLabel->setFont(overlayFont);
        primaryReadOverlayLabel->setStyleSheet(
            "QLabel {"
            " color: rgb(52, 64, 84);"
            " background-color: rgba(255, 255, 255, 232);"
            " border: 1px solid rgba(52, 64, 84, 48);"
            " border-radius: 8px;"
            " padding: 10px 18px;"
            "}");
        primaryReadOverlayLabel->setMinimumWidth(230);
        layout->addWidget(primaryReadOverlayLabel, 0, Qt::AlignCenter);
        layout->addStretch(1);

        primaryReadOverlay->hide();
        viewport->installEventFilter(this);
    }

    if (primaryReadOverlayTimer == nullptr)
    {
        primaryReadOverlayTimer = new QTimer(this);
        primaryReadOverlayTimer->setInterval(240);
        connect(primaryReadOverlayTimer, &QTimer::timeout, this, [this]() {
            if (primaryReadOverlay == nullptr || !primaryReadOverlay->isVisible())
                return;
            primaryReadOverlayFrame = (primaryReadOverlayFrame + 1) % 4;
            updatePrimaryReadOverlayText();
        });
    }

    updatePrimaryReadOverlayGeometry();
    updatePrimaryReadOverlayText();
}

void MainWindow::updatePrimaryReadOverlayGeometry()
{
    if (primaryReadOverlay == nullptr || primarySettingsUnifiedTable == nullptr)
        return;

    if (auto* viewport = primarySettingsUnifiedTable->viewport())
    {
        primaryReadOverlay->setGeometry(viewport->rect());
        primaryReadOverlay->raise();
    }
}

void MainWindow::updatePrimaryReadOverlayText()
{
    if (primaryReadOverlayLabel == nullptr)
        return;

    static const QStringList kFrames = {
        trMain("Р§С‚РµРЅРёРµ РЅР°СЃС‚СЂРѕРµРє"),
        trMain("Р§С‚РµРЅРёРµ РЅР°СЃС‚СЂРѕРµРє."),
        trMain("Р§С‚РµРЅРёРµ РЅР°СЃС‚СЂРѕРµРє.."),
        trMain("Р§С‚РµРЅРёРµ РЅР°СЃС‚СЂРѕРµРє...")
    };
    primaryReadOverlayLabel->setText(kFrames.at(primaryReadOverlayFrame % kFrames.size()));
}

void MainWindow::setPrimaryReadInProgress(bool active)
{
    ensurePrimaryReadOverlay();
    primaryReadInProgress = active;

    if (ui->readSettingsButton != nullptr)
    {
        if (primaryReadButtonText.isEmpty())
            primaryReadButtonText = ui->readSettingsButton->text();
        ui->readSettingsButton->setEnabled(!active);
        ui->readSettingsButton->setText(active ? trMain("Р§С‚РµРЅРёРµ...") : primaryReadButtonText);
    }

    if (primaryReadOverlayTimer != nullptr)
    {
        if (active)
            primaryReadOverlayTimer->start();
        else
            primaryReadOverlayTimer->stop();
    }

    if (primaryReadOverlay != nullptr)
    {
        if (active)
        {
            primaryReadOverlayFrame = 0;
            updatePrimaryReadOverlayGeometry();
            updatePrimaryReadOverlayText();
            primaryReadOverlay->show();
            primaryReadOverlay->raise();
        }
        else
        {
            primaryReadOverlay->hide();
        }
    }
}

void MainWindow::cancelPrimaryReadRequest()
{
    ++primaryReadRequestSeq;
    primaryReadIoIssued = false;
    setPrimaryReadInProgress(false);
    releaseExclusiveWriteWindow();
}

void MainWindow::applyPrimarySensorVisuals()
{
    if (primarySettingsUnifiedTable == nullptr || primarySensorCombo == nullptr)
        return;

    const bool methaneSelected = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
    const QColor currentColor = methaneSelected ? ::ui::theme::kSensorTypeCH4 : ::ui::theme::kSensorTypeCO;

    QPalette comboPalette = primarySensorCombo->palette();
    comboPalette.setColor(QPalette::Button, currentColor);
    comboPalette.setColor(QPalette::Base, Qt::white);
    comboPalette.setColor(QPalette::Text, Qt::black);
    comboPalette.setColor(QPalette::ButtonText, Qt::black);
    comboPalette.setColor(QPalette::Highlight, Qt::white);
    comboPalette.setColor(QPalette::HighlightedText, Qt::black);
    primarySensorCombo->setPalette(comboPalette);

    if (auto* comboView = primarySensorCombo->view(); comboView != nullptr)
    {
        QPalette viewPalette = comboView->palette();
        viewPalette.setColor(QPalette::Base, Qt::white);
        viewPalette.setColor(QPalette::Text, Qt::black);
        viewPalette.setColor(QPalette::Highlight, Qt::white);
        viewPalette.setColor(QPalette::HighlightedText, Qt::black);
        comboView->setPalette(viewPalette);
    }

    primarySensorCombo->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    primarySensorCombo->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);

    auto* sensorValueItem = primarySettingsUnifiedTable->item(kPrimaryRowSensorType, 1);
    if (sensorValueItem != nullptr)
        sensorValueItem->setBackground(QBrush(currentColor));
}

app::ui::presenters::SettingsReadPresenter::Context
MainWindow::makePrimarySettingsReadContext(bool disableTempComp) const
{
    app::ui::presenters::SettingsReadPresenter::Context context{};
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
    context.hasValveCombo = (primaryValveCombo != nullptr);
    context.hasClassCombo = (primaryClassCombo != nullptr);
    context.hasSensorCombo = (primarySensorCombo != nullptr);
    context.disableTempComp = disableTempComp;
    return context;
}

app::ui::presenters::SettingsWritePresenter::Context
MainWindow::makePrimarySettingsWriteContext(const std::function<QString(int)>& textAtRow) const
{
    app::ui::presenters::SettingsWritePresenter::Context context{};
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
    context.methaneSelected = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
    context.tempCompTableOk = tempCompTableOk;
    context.lifeCounterValue = ui->lifeCounterSpinBox->value();
    context.valveValue = toProtocolValve(valveModeFromCombo(primaryValveCombo));
    context.sensorTypeValue = toProtocolSensorType(sensorTypeFromCombo(primarySensorCombo));
    context.deviceClassValue = toProtocolDeviceClass(deviceClassFromCombo(primaryClassCombo));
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

app::ui::presenters::SettingsValidationPresenter::Context
MainWindow::makePrimarySettingsValidationContext(
    const std::function<QString(int)>& textAtRow,
    const std::function<void(int, const QColor&)>& setRowColor) const
{
    const bool valveOk = (primaryValveCombo == nullptr ||
                          (valveModeFromCombo(primaryValveCombo) == UiValveMode::WithValve ||
                           valveModeFromCombo(primaryValveCombo) == UiValveMode::WithoutValve));
    const bool classOk = (primaryClassCombo != nullptr &&
                          (deviceClassFromCombo(primaryClassCombo) == UiDeviceClass::Domestic ||
                           deviceClassFromCombo(primaryClassCombo) == UiDeviceClass::Industrial));
    const bool sensorOk = (primarySensorCombo != nullptr &&
                           (sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4 ||
                            sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CO));

    app::ui::presenters::SettingsValidationPresenter::Context context{};
    context.isRegistered = activate.IsRegistered();
    context.hasSerialNumberAccess = activate.HasAccess(app::core::access_keys::kSerialNumber);
    context.hasThresholdsAccess = activate.HasAccess(app::core::access_keys::kThresholds);
    context.hasTempThresholdsAccess = activate.HasAccess(app::core::access_keys::kTempThresholds);
    context.hasTempCompAccess = activate.HasAccess(app::core::access_keys::kTempComp);
    context.hasDeviceClassAccess = activate.HasAccess(app::core::access_keys::kDeviceClass);
    context.hasSensorTypeAccess = activate.HasAccess(app::core::access_keys::kSensorType);
    context.methaneSelected = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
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
    const app::ui::presenters::SettingsReadPresenter::Result& result)
{
    auto setPrimary = [this](int row, const QString& value) {
        if (primarySettingsUnifiedTable == nullptr)
            return;
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };

    primaryVersionText = result.versionText;
    for (const auto& rowValue : result.values)
        setPrimary(rowValue.row, rowValue.value);
    if (result.lifeCounter.has_value())
        ui->lifeCounterSpinBox->setValue(*result.lifeCounter);
    if (primaryValveCombo != nullptr && result.valveIndex >= 0)
        primaryValveCombo->setCurrentIndex(result.valveIndex);
    if (primaryClassCombo != nullptr && result.classIndex >= 0)
        primaryClassCombo->setCurrentIndex(result.classIndex);
    if (primarySensorCombo != nullptr && result.sensorIndex >= 0)
        primarySensorCombo->setCurrentIndex(result.sensorIndex);
}

void MainWindow::syncPrimarySettingsUnifiedFromLegacy()
{
    if (primarySettingsUnifiedTable == nullptr)
        return;

    if (primarySettingsSyncInProgress)
        return;

    primarySettingsSyncInProgress = true;
    QSignalBlocker blocker(primarySettingsUnifiedTable);

    auto setPrimaryValue = [this](int row, const QString& value) {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };
    auto setPrimaryIfEmpty = [this](int row, const QString& value) {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr && item->text().trimmed().isEmpty())
            item->setText(value);
    };

    const QString versionText = primaryVersionText.isEmpty() ? "n/a" : primaryVersionText;
    setPrimaryValue(kPrimaryRowVersion, versionText);
    setPrimaryValue(kPrimaryRowDeviceClass, toLabel(deviceClassFromCombo(primaryClassCombo)));
    setPrimaryValue(kPrimaryRowSensorType, toLabel(sensorTypeFromCombo(primarySensorCombo)));
    setPrimaryValue(kPrimaryRowValveMode, toLabel(valveModeFromCombo(primaryValveCombo)));
    setPrimaryIfEmpty(kPrimaryRowAddress, "0");
    setPrimaryIfEmpty(kPrimaryRowSerial, "0");
    setPrimaryIfEmpty(kPrimaryRowThreshold1, "0");
    setPrimaryIfEmpty(kPrimaryRowThreshold2, "0");
    setPrimaryIfEmpty(kPrimaryRowOverload, "0");
    setPrimaryIfEmpty(kPrimaryRowTempThreshold1, QString::number(40));
    setPrimaryIfEmpty(kPrimaryRowTempThreshold2, QString::number(70));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));

    bool okAddr = false;
    const int addrValue = primarySettingsUnifiedTable->item(kPrimaryRowAddress, 1)->text().toInt(&okAddr);
    bool okSN = false;
    const int snValue = primarySettingsUnifiedTable->item(kPrimaryRowSerial, 1)->text().toInt(&okSN);

    if (primaryAddrSpin != nullptr)
    {
        QSignalBlocker spinBlock(primaryAddrSpin);
        primaryAddrSpin->setValue(okAddr ? addrValue : primaryAddrSpin->minimum());
        primaryAddrSpinLastValue = primaryAddrSpin->value();
    }
    if (primarySerialSpin != nullptr)
    {
        QSignalBlocker spinBlock(primarySerialSpin);
        primarySerialSpin->setValue(okSN ? snValue : primarySerialSpin->minimum());
        primarySerialSpinLastValue = primarySerialSpin->value();
    }
    const bool hasSN = activate.HasAccess(app::core::access_keys::kSerialNumber);
    const bool hasThresholds = activate.HasAccess(app::core::access_keys::kThresholds);
    const bool hasTempThresholds = activate.HasAccess(app::core::access_keys::kTempThresholds);
    const bool hasTempComp = activate.HasAccess(app::core::access_keys::kTempComp);
    const bool hasDeviceClass = activate.HasAccess(app::core::access_keys::kDeviceClass);
    const bool hasSensorType = activate.HasAccess(app::core::access_keys::kSensorType);
    const bool methaneSensor = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
    const bool registeredUser = activate.IsRegistered();

    if (!registeredUser)
    {
        for (int row = 0; row < kPrimaryRowCount; ++row)
            primarySettingsUnifiedTable->setRowHidden(
                row,
                row != kPrimaryRowVersion && row != kPrimaryRowAddress && row != kPrimaryRowValveMode);
    }
    else
    {
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowVersion, false);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowAddress, false);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowSerial, !hasSN);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowThreshold1, !hasThresholds);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowThreshold2, !hasThresholds);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowOverload, !hasThresholds);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTempThreshold1, !hasTempThresholds || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTempThreshold2, !hasTempThresholds || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowDeviceClass, !hasDeviceClass);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowSensorType, !hasSensorType);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowValveMode, false);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp1, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp2, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp3, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff1, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff2, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff3, !hasTempComp || !methaneSensor);
        primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff4, !hasTempComp || !methaneSensor);
    }

    applyPrimarySensorVisuals();

    primarySettingsSyncInProgress = false;
}

void MainWindow::syncPrimarySettingsLegacyFromUnified(int row)
{
    if (primarySettingsUnifiedTable == nullptr || row < 0 || row >= kPrimaryRowCount)
        return;

    auto* source = primarySettingsUnifiedTable->item(row, 1);
    if (source == nullptr)
        return;

    primarySettingsSyncInProgress = true;

    QString value = source->text();
    bool tempCompChanged = false;
    switch (row)
    {
    case kPrimaryRowVersion:
        // Version is read-only in unified table.
        break;
    case kPrimaryRowAddress:
        if (primaryAddrSpin != nullptr)
        {
            bool ok = false;
            const int parsed = value.toInt(&ok);
            QSignalBlocker spinBlock(primaryAddrSpin);
            primaryAddrSpin->setValue(ok ? parsed : primaryAddrSpin->minimum());
            primaryAddrSpinLastValue = primaryAddrSpin->value();
            source->setText(QString::number(primaryAddrSpin->value()));
        }
        break;
    case kPrimaryRowSerial:
        if (primarySerialSpin != nullptr)
        {
            bool ok = false;
            const int parsed = value.toInt(&ok);
            QSignalBlocker spinBlock(primarySerialSpin);
            primarySerialSpin->setValue(ok ? parsed : primarySerialSpin->minimum());
            primarySerialSpinLastValue = primarySerialSpin->value();
            source->setText(QString::number(primarySerialSpin->value()));
        }
        break;
    case kPrimaryRowTCompTemp1:
    case kPrimaryRowTCompTemp2:
    case kPrimaryRowTCompTemp3:
    case kPrimaryRowTCompCoeff1:
    case kPrimaryRowTCompCoeff2:
    case kPrimaryRowTCompCoeff3:
    case kPrimaryRowTCompCoeff4:
        tempCompChanged = true;
        break;
    case kPrimaryRowDeviceClass:
        if (primaryClassCombo != nullptr)
        {
            source->setText(toLabel(deviceClassFromCombo(primaryClassCombo)));
        }
        break;
    case kPrimaryRowSensorType:
        if (primarySensorCombo != nullptr)
        {
            source->setText(toLabel(sensorTypeFromCombo(primarySensorCombo)));
            typeGasDetector();
        }
        break;
    case kPrimaryRowValveMode:
        if (primaryValveCombo != nullptr)
        {
            source->setText(toLabel(valveModeFromCombo(primaryValveCombo)));
        }
        break;
    default:
        break;
    }

    primarySettingsSyncInProgress = false;
    if (tempCompChanged)
    {
        verifyTempCompTab();
        settingsTabChanged();
    }
}

void MainWindow::syncPrimarySettingsLegacyForVerification()
{
    if (primarySettingsUnifiedTable == nullptr)
        return;

    QSignalBlocker blockPrimary(primarySettingsUnifiedTable);

    auto unifiedText = [this](int row) -> QString {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        return item == nullptr ? QString() : item->text().trimmed();
    };
    auto setUnifiedText = [this](int row, const QString& value) {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };
    auto setUnifiedIfEmpty = [this](int row, const QString& value) {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr && item->text().trimmed().isEmpty())
            item->setText(value);
    };

    QString address = unifiedText(kPrimaryRowAddress);
    if (address.isEmpty() && primaryAddrSpin != nullptr)
        address = QString::number(primaryAddrSpin->value());
    if (address.isEmpty())
        address = "0";
    setUnifiedText(kPrimaryRowAddress, address);

    QString serial = unifiedText(kPrimaryRowSerial);
    if (serial.isEmpty() && primarySerialSpin != nullptr)
        serial = QString::number(primarySerialSpin->value());
    if (serial.isEmpty())
        serial = "0";
    setUnifiedText(kPrimaryRowSerial, serial);
    setUnifiedIfEmpty(kPrimaryRowThreshold1, "0");
    setUnifiedIfEmpty(kPrimaryRowThreshold2, "0");
    setUnifiedIfEmpty(kPrimaryRowOverload, "0");
    setUnifiedIfEmpty(kPrimaryRowTempThreshold1, QString::number(40));
    setUnifiedIfEmpty(kPrimaryRowTempThreshold2, QString::number(70));

    const bool methaneSelected = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
    if (methaneSelected && activate.HasAccess(app::core::access_keys::kTempComp))
    {
        setUnifiedIfEmpty(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        setUnifiedIfEmpty(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        setUnifiedIfEmpty(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));
    }
}

void MainWindow::setupCalibrationTabLayout()
{
    if (ui->calibrationTab == nullptr || ui->calibrationTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->calibrationTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* calibGroup = new QGroupBox(trMain("Р“СЂР°РґСѓРёСЂРѕРІРєР°"), ui->calibrationTab);
    auto* calibGroupLayout = new QVBoxLayout(calibGroup);
    calibGroupLayout->setContentsMargins(6, 6, 6, 6);
    calibGroupLayout->setSpacing(4);

    auto* topRow = new QWidget(calibGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(6);
    topLayout->addWidget(ui->calibrationToolbarContainer, 1);

    auto* pgsPanel = new QWidget(topRow);
    auto* pgsLayout = new QHBoxLayout(pgsPanel);
    pgsLayout->setContentsMargins(0, 0, 0, 0);
    pgsLayout->setSpacing(6);
    ui->calibrationPgsLabel->setVisible(false);
    pgsLayout->addWidget(ui->calibrationPgsSelectorContainer, 0, Qt::AlignVCenter);
    if (ui->gasMixButtonsLayout != nullptr)
    {
        for (int i = ui->gasMixButtonsLayout->count() - 1; i >= 0; --i)
        {
            QLayoutItem* item = ui->gasMixButtonsLayout->itemAt(i);
            if (item != nullptr && item->spacerItem() != nullptr)
            {
                item = ui->gasMixButtonsLayout->takeAt(i);
                delete item;
            }
        }
        ui->gasMixButtonsLayout->setSpacing(4);
    }
    ui->setGasMix1RadioButton->setText(trMain("РџР“РЎ 1"));
    ui->setGasMix2RadioButton->setText(trMain("РџР“РЎ 2"));
    ui->setGasMix3RadioButton->setText(trMain("РџР“РЎ 3"));
    const QString pgsButtonStyle =
        "QRadioButton { padding: 3px 8px; border: 1px solid #9A9A9A; background: #F3F3F3; border-radius: 3px; }"
        "QRadioButton:hover { background: #FFFFFF; }"
        "QRadioButton:checked { background: #D9E9FF; border-color: #4B7BB7; font-weight: 700; }"
        "QRadioButton::indicator { width: 0px; height: 0px; }";
    ui->setGasMix1RadioButton->setStyleSheet(pgsButtonStyle);
    ui->setGasMix2RadioButton->setStyleSheet(pgsButtonStyle);
    ui->setGasMix3RadioButton->setStyleSheet(pgsButtonStyle);
    ui->setGasMix1RadioButton->setMinimumWidth(58);
    ui->setGasMix2RadioButton->setMinimumWidth(58);
    ui->setGasMix3RadioButton->setMinimumWidth(58);

    currentGasMixLabel = new QLabel(trMain("РўРµРєСѓС‰РёР№ РџР“РЎ: РџР“РЎ 1"), pgsPanel);
    currentGasMixLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    QFont currentGasMixFont = currentGasMixLabel->font();
    currentGasMixFont.setBold(true);
    currentGasMixLabel->setFont(currentGasMixFont);
    pgsLayout->addWidget(currentGasMixLabel, 0, Qt::AlignVCenter);
    pgsLayout->addWidget(ui->calibrateSelectedButton, 0, Qt::AlignVCenter);
    topLayout->addWidget(pgsPanel, 0);
    calibGroupLayout->addWidget(topRow, 0);

    auto* dataRow = new QWidget(calibGroup);
    auto* dataLayout = new QHBoxLayout(dataRow);
    dataLayout->setContentsMargins(0, 0, 0, 0);
    dataLayout->setSpacing(6);
    dataLayout->addWidget(ui->calibrationTableWidget, 1);
    calibGroupLayout->addWidget(dataRow, 1);

    auto* mixRow = new QWidget(calibGroup);
    auto* mixLayout = new QHBoxLayout(mixRow);
    mixLayout->setContentsMargins(0, 0, 0, 0);
    mixLayout->setSpacing(6);

    auto configurePgsTableLayout = [](QGroupBox* group, QTableWidget* table) {
        if (group == nullptr || table == nullptr)
            return;

        table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);

        if (group->layout() == nullptr)
        {
            auto* groupLayout = new QVBoxLayout(group);
            groupLayout->setContentsMargins(8, 8, 8, 8);
            groupLayout->setSpacing(0);
            groupLayout->addWidget(table, 1);
        }
    };
    configurePgsTableLayout(ui->methanePgsGroupBox, ui->methaneTableWidget);
    configurePgsTableLayout(ui->carbonMonoxidePgsGroupBox, ui->carbonMonoxideTableWidget);

    const int bottomGroupMinHeight = 92;
    ui->methanePgsGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui->carbonMonoxidePgsGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui->calibrationInfoGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui->methanePgsGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->carbonMonoxidePgsGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->calibrationInfoGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    mixLayout->addWidget(ui->methanePgsGroupBox, 2);
    mixLayout->addWidget(ui->carbonMonoxidePgsGroupBox, 2);
    mixLayout->addWidget(ui->calibrationInfoGroupBox, 1);

    calibGroupLayout->addWidget(mixRow, 0);
    tabLayout->addWidget(calibGroup, 1);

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

    clearPollingRowStale(row);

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
        setNoReplyRowFlag(row, false);
        const int absoluteAddr = pollBaseAddressCurrent + row;
        markPollingAddrSuccess(absoluteAddr);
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
    updateSignalCell(ui->workModeTableWidget, row, absoluteAddr);
    updateSignalCell(ui->calibrationTableWidget, row, absoluteAddr);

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
                                         ? trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ РІС‹Р±СЂР°РЅРЅС‹Рµ")
                                         : trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ РѕРїСЂР°С€РёРІР°РµРјС‹Рµ"));

    const int targetCount = useSelectedRows ? eligibleSelectedCount : polledEligibleCount;
    const bool enabled = calibTableOk && enabledByGas && targetCount > 0;
    ui->calibrateSelectedButton->setEnabled(enabled);

    if (!calibTableOk)
        ui->calibrateSelectedButton->setToolTip(trMain("РџСЂРѕРІРµСЂСЊС‚Рµ Р·РЅР°С‡РµРЅРёСЏ РџР“РЎ РІ С‚Р°Р±Р»РёС†Р°С…: РµСЃС‚СЊ РѕС€РёР±РєРё РІРІРѕРґР°."));
    else if (!hasConnectedPolled)
        ui->calibrateSelectedButton->setToolTip(trMain("РќРµС‚ РѕРїСЂР°С€РёРІР°РµРјС‹С… РґР°С‚С‡РёРєРѕРІ РґР»СЏ РіСЂР°РґСѓРёСЂРѕРІРєРё."));
    else
    {
        const QString pgs = gasMixLabel(currentGasMix);

        if (useSelectedRows)
            ui->calibrateSelectedButton->setToolTip(trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ РІС‹Р±СЂР°РЅРЅС‹Рµ РґР°С‚С‡РёРєРё ") + pgs);
        else
            ui->calibrateSelectedButton->setToolTip(trMain("Р“СЂР°РґСѓРёСЂРѕРІР°С‚СЊ РѕРїСЂР°С€РёРІР°РµРјС‹Рµ РґР°С‚С‡РёРєРё ") + pgs);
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
        return trMain("РџР“РЎ 2");
    if (gasMix == GasMixTable::GasMix3)
        return trMain("РџР“РЎ 3");
    return trMain("РџР“РЎ 1");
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

std::unique_ptr<domain::SgitemData> MainWindow::sessionResultAt(int index)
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

void MainWindow::setNoReplyRowFlag(int row, bool noReply)
{
    if (row >= 0 && row < noReplyRows.size())
        noReplyRows[row] = noReply;
}

app::ui::models::DeviceUiState MainWindow::currentRowVisualState(int row) const
{
    app::ui::models::DeviceUiState state;
    if (row < 0)
        return state;

    state.excluded = excluded.contains(row);
    state.noReply = (row < noReplyRows.size()) ? noReplyRows[row] : false;
    state.stale = (row < stalePollingRows.size()) ? stalePollingRows[row] : false;
    if (row < static_cast<int>(sgitemArr.size()))
    {
        state.connected = sgitemArr.at(row)->GetState().Connected;
        state.deprecatedProtocol = sgitemArr.at(row)->IsDeprecatedProtocol();
    }
    return state;
}

bool MainWindow::pollingRowHasVisibleData(int row) const
{
    if (row < 0)
        return false;

    auto tableRowHasData = [row](const QTableWidget* table) {
        if (table == nullptr || row >= table->rowCount())
            return false;

        for (int column = 0; column < table->columnCount(); ++column)
        {
            const auto* item = table->item(row, column);
            if (item != nullptr && !item->text().trimmed().isEmpty())
                return true;
        }
        return false;
    };

    return tableRowHasData(ui->workModeTableWidget) || tableRowHasData(ui->calibrationTableWidget);
}

void MainWindow::markPollingRowsStaleForActiveRange()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < stalePollingRows.size(); ++row)
    {
        if (row < activeCount)
            markPollingRowStale(row);
        else
            stalePollingRows[row] = false;
    }
}

void MainWindow::markPollingRowStale(int row)
{
    if (row < 0 || row >= stalePollingRows.size())
        return;
    stalePollingRows[row] = !excluded.contains(row) && pollingRowHasVisibleData(row);
}

void MainWindow::clearPollingRowStale(int row)
{
    if (row >= 0 && row < stalePollingRows.size())
        stalePollingRows[row] = false;
}

void MainWindow::clearAllPollingRowsStale()
{
    stalePollingRows.fill(false);
}

void MainWindow::preservePollingVisualState(int row)
{
    if (row < 0 || row >= preservedPollingRowVisuals.size())
        return;

    preservedPollingRowStates[row] = currentRowVisualState(row);
    preservedPollingRowVisuals[row] = true;
}

void MainWindow::preservePollingVisualStateForActiveRange()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < activeCount && row < preservedPollingRowVisuals.size(); ++row)
    {
        if (excluded.contains(row))
            continue;
        preservePollingVisualState(row);
    }
}

void MainWindow::clearPreservedPollingVisualState(int row)
{
    if (row < 0 || row >= preservedPollingRowVisuals.size())
        return;

    preservedPollingRowVisuals[row] = false;
    preservedPollingRowStates[row] = app::ui::models::DeviceUiState{};
}

void MainWindow::clearAllPreservedPollingVisualState()
{
    preservedPollingRowVisuals.fill(false);
    for (auto& state : preservedPollingRowStates)
        state = app::ui::models::DeviceUiState{};
}

void MainWindow::ensureSignalColumn()
{
    auto ensureTableSignalColumn = [](QTableWidget* table, int signalColumn) {
        if (table == nullptr)
            return;
        if (table->columnCount() <= signalColumn)
            table->setColumnCount(signalColumn + 1);
        auto labels = table->horizontalHeaderItem(signalColumn);
        if (labels == nullptr)
            table->setHorizontalHeaderItem(signalColumn, new QTableWidgetItem(trMain("РЎРІСЏР·СЊ")));
        else
            labels->setText(trMain("РЎРІСЏР·СЊ"));
    };

    ensureTableSignalColumn(ui->workModeTableWidget, kSignalColumnWork);
    ensureTableSignalColumn(ui->calibrationTableWidget, kSignalColumnCalibration);

    if (ui->workModeTableWidget != nullptr)
    {
        ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(kSignalColumnWork, QHeaderView::Fixed);
        ui->workModeTableWidget->setColumnWidth(kSignalColumnWork, kSignalColumnWidthPx);
    }
    if (ui->calibrationTableWidget != nullptr)
    {
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(kSignalColumnCalibration, QHeaderView::Fixed);
        ui->calibrationTableWidget->setColumnWidth(kSignalColumnCalibration, kSignalColumnWidthPx);
    }
}

int MainWindow::signalColumnForTable(const QTableWidget* table) const
{
    if (table == ui->workModeTableWidget)
        return kSignalColumnWork;
    if (table == ui->calibrationTableWidget)
        return kSignalColumnCalibration;
    return -1;
}

void MainWindow::recordPollRequestIssued(int absoluteAddr)
{
    pollSignalStats.recordRequestIssued(absoluteAddr);
}

void MainWindow::recordPollSuccess(int absoluteAddr)
{
    pollSignalStats.recordSuccess(absoluteAddr);
}

void MainWindow::recordPollError(int absoluteAddr)
{
    pollSignalStats.recordError(absoluteAddr);
}

void MainWindow::updateSignalCell(QTableWidget* table, int row, int absoluteAddr)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    const int activeCount = activePollDeviceCount();
    if (row >= activeCount || excluded.contains(row))
    {
        const int signalColumn = signalColumnForTable(table);
        if (signalColumn >= 0 && signalColumn < table->columnCount())
        {
            removeLinkQualityBarWidget(table, row, signalColumn);
            auto* item = table->item(row, signalColumn);
            if (item == nullptr)
            {
                item = new QTableWidgetItem();
                item->setTextAlignment(Qt::AlignCenter);
                table->setItem(row, signalColumn, item);
            }
            item->setText(QString());
            item->setToolTip(QString());
            item->setBackground(QBrush());
        }
        return;
    }

    const int signalColumn = signalColumnForTable(table);
    if (signalColumn < 0 || signalColumn >= table->columnCount())
        return;

    auto* item = table->item(row, signalColumn);
    if (item == nullptr)
    {
        item = new QTableWidgetItem();
        item->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, signalColumn, item);
    }

    const int samples = pollSignalStats.signalSamplesForAddr(absoluteAddr);
    const int level = pollSignalStats.signalLevelForAddr(absoluteAddr);
    if (auto* bar = ensureLinkQualityBarWidget(table, row, signalColumn))
    {
        bar->setState(level, samples, true);
        bar->setRowBackgroundColor(resolveRowBackgroundColor(table, row, signalColumn));
        bar->setToolTip(pollSignalStats.signalTooltipForAddr(absoluteAddr));
    }
    item->setText(QString());
    item->setToolTip(pollSignalStats.signalTooltipForAddr(absoluteAddr));
}

void MainWindow::refreshSignalTooltipsForCurrentRange()
{
    const int activeCount = activePollDeviceCount();
    const int baseAddr = pollBaseAddressCurrent;

    const auto refreshForTable = [this, activeCount, baseAddr](QTableWidget* table) {
        if (table == nullptr)
            return;

        const int signalColumn = signalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;

        const int rowCount = table->rowCount();
        for (int row = 0; row < rowCount; ++row)
        {
            auto* item = table->item(row, signalColumn);
            if (item == nullptr)
                continue;

            if (row < activeCount && !excluded.contains(row))
            {
                const int absoluteAddr = baseAddr + row;
                const QString tooltip = pollSignalStats.signalTooltipForAddr(absoluteAddr);
                item->setToolTip(tooltip);
                if (auto* bar = dynamic_cast<widgets::LinkQualityBarWidget*>(table->cellWidget(row, signalColumn)))
                    bar->setToolTip(tooltip);
            }
            else
            {
                item->setToolTip(QString());
            }
        }
    };

    refreshForTable(ui->workModeTableWidget);
    refreshForTable(ui->calibrationTableWidget);
}

void MainWindow::refreshVisibleSignalTooltipAtCursor()
{
    if (!QToolTip::isVisible())
        return;

    const QPoint globalPos = QCursor::pos();
    const auto refreshForTable = [this, globalPos](QTableWidget* table) -> bool {
        if (table == nullptr || table->viewport() == nullptr || !table->isVisible())
            return false;

        const int signalColumn = signalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return false;

        const QPoint viewportPos = table->viewport()->mapFromGlobal(globalPos);
        if (!table->viewport()->rect().contains(viewportPos))
            return false;

        auto* item = table->itemAt(viewportPos);
        if (item == nullptr || item->column() != signalColumn)
            return false;

        const int row = item->row();
        const int activeCount = activePollDeviceCount();
        if (row < 0 || row >= activeCount || excluded.contains(row))
            return false;

        const int absoluteAddr = pollBaseAddressCurrent + row;
        const QString tooltip = pollSignalStats.signalTooltipForAddr(absoluteAddr);
        if (tooltip.isEmpty())
            return false;

        const QRect cellRect = table->visualItemRect(item);
        QToolTip::showText(globalPos, tooltip, table->viewport(), cellRect, 5000);
        return true;
    };

    if (refreshForTable(ui->workModeTableWidget))
        return;
    refreshForTable(ui->calibrationTableWidget);
}

void MainWindow::refreshSignalCellsForCurrentRange(bool preserveExcluded)
{
    const int activeCount = activePollDeviceCount();
    const int baseAddr = pollBaseAddressCurrent;

    const auto refreshForTable = [this, activeCount, baseAddr, preserveExcluded](QTableWidget* table) {
        if (table == nullptr)
            return;

        const int signalColumn = signalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;

        const int rowCount = table->rowCount();
        for (int row = 0; row < rowCount; ++row)
        {
            auto* item = table->item(row, signalColumn);
            if (item == nullptr)
            {
                item = new QTableWidgetItem();
                item->setTextAlignment(Qt::AlignCenter);
                table->setItem(row, signalColumn, item);
            }

            if (row < activeCount && !excluded.contains(row))
            {
                ensureLinkQualityBarWidget(table, row, signalColumn);
                updateSignalCell(table, row, baseAddr + row);
            }
            else
            {
                if (preserveExcluded && row < activeCount && excluded.contains(row))
                    continue;
                removeLinkQualityBarWidget(table, row, signalColumn);
                item->setText(QString());
                item->setToolTip(QString());
                item->setBackground(QBrush());
            }
        }
    };

    refreshForTable(ui->workModeTableWidget);
    refreshForTable(ui->calibrationTableWidget);
}

void MainWindow::resetSignalStats()
{
    pollSignalStats.reset();
}

void MainWindow::applySignalStatsSettings()
{
    const bool enabled = (mySettings != nullptr) ? mySettings->SignalStatsEnabled : true;
    pollSignalStats.setEnabled(enabled);

    auto applyForTable = [this, enabled](QTableWidget* table) {
        if (table == nullptr)
            return;
        const int signalColumn = signalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;
        table->setColumnHidden(signalColumn, !enabled);
    };

    applyForTable(ui->workModeTableWidget);
    applyForTable(ui->calibrationTableWidget);
    refreshSignalCellsForCurrentRange();
}

bool MainWindow::shouldDeferPollingAddrInRange(int absoluteAddr, int baseAddr, int activeDeviceCount)
{
    return pollingProbeScheduler.ShouldDeferInRange(absoluteAddr, baseAddr, activeDeviceCount, excluded);
}

void MainWindow::consumeDeferredPollingAddr(int absoluteAddr)
{
    pollingProbeScheduler.ConsumeDeferred(absoluteAddr);
}

void MainWindow::markPollingAddrNoReply(int absoluteAddr)
{
    pollingProbeScheduler.MarkNoReply(absoluteAddr);
}

void MainWindow::markPollingAddrSuccess(int absoluteAddr)
{
    pollingProbeScheduler.MarkSuccess(absoluteAddr);
}

void MainWindow::onPollingAddrScheduled(int absoluteAddr)
{
    pollingProbeScheduler.OnScheduled(absoluteAddr);
}

void MainWindow::resetPollingPriorityForNonPolledAddrs(int baseAddr, int activeDeviceCount)
{
    pollingProbeScheduler.ResetForNonPolledAddrs(baseAddr, activeDeviceCount, excluded);
}

void MainWindow::setResponseOk()
{
    pulseStatusRx();
}

void MainWindow::setResponseNoReply()
{
    // Response text indicator is replaced by RX/TX LED pulses.
}

void MainWindow::setResponseNA()
{
    // Keep status bar clean: no central OK/OBRIV/NA text.
}

void MainWindow::pulseStatusRx()
{
    if (statusRxIndicator == nullptr)
        return;
    statusRxLastActivityMs = QDateTime::currentMSecsSinceEpoch();
    updateStatusIoIndicators(false);
}

void MainWindow::pulseStatusTx()
{
    if (statusTxIndicator == nullptr)
        return;
    statusTxLastActivityMs = QDateTime::currentMSecsSinceEpoch();
    updateStatusIoIndicators(false);
}

void MainWindow::updateStatusIoIndicators(bool advanceBlinkPhase)
{
    if (statusRxIndicator == nullptr || statusTxIndicator == nullptr)
        return;

    if (statusIoWidget != nullptr && !statusIoWidget->isVisible())
    {
        statusRxIndicator->setState(false);
        statusTxIndicator->setState(false);
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool rxActive = statusRxLastActivityMs > 0 && (nowMs - statusRxLastActivityMs) <= kStatusIoActivityWindowMs;
    const bool txActive = statusTxLastActivityMs > 0 && (nowMs - statusTxLastActivityMs) <= kStatusIoActivityWindowMs;
    if (advanceBlinkPhase)
        statusIoBlinkPhase = !statusIoBlinkPhase;
    else if (!statusIoBlinkPhase && (rxActive || txActive))
        statusIoBlinkPhase = true;
    statusRxIndicator->setState(rxActive && statusIoBlinkPhase);
    statusTxIndicator->setState(txActive && statusIoBlinkPhase);
}

void MainWindow::setOperationPendingStatus(const QString& text)
{
    statusBarCoordinator.SetPending(text);
}

void MainWindow::setPollingExchangePendingStatus(int absoluteAddr, const QString& phase)
{
    Q_UNUSED(phase);
    pollingStatusActive = true;
    pollingStatusCurrentAddr = absoluteAddr;
    if (pollingStatsStartedMs == 0)
        pollingStatsStartedMs = QDateTime::currentMSecsSinceEpoch();
    pulseStatusTx();
    refreshPollingExchangeStatus(false);
}

void MainWindow::setPollingExchangeResultStatus(int absoluteAddr, bool success)
{
    pollingStatusActive = true;
    pollingStatusCurrentAddr = absoluteAddr;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (success)
    {
        if (pollingStatsStartedMs == 0)
            pollingStatsStartedMs = nowMs;
        ++pollingStatusSuccessCount;
        pollingSuccessTimestampsMs.append(nowMs);
    }
    else
        ++pollingStatusErrCount;
    refreshPollingExchangeStatus(false);
}

void MainWindow::setPollingIdleStatus()
{
    pollingStatusActive = false;
    pollingStatusCurrentAddr = -1;
    statusBarCoordinator.SetQuery(trMain("РћРїСЂРѕСЃ: РѕР¶РёРґР°РЅРёРµ"));
}

void MainWindow::refreshPollingExchangeStatus(bool force)
{
    if (!pollingStatusActive)
        return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    constexpr qint64 kUiUpdateIntervalMs = 280;
    constexpr qint64 kSuccessRateWindowMs = 1500;
    if (!force && pollingStatusLastUiUpdateMs > 0 &&
        (nowMs - pollingStatusLastUiUpdateMs) < kUiUpdateIntervalMs)
    {
        return;
    }

    pollingStatusLastUiUpdateMs = nowMs;

    while (!pollingSuccessTimestampsMs.isEmpty() &&
           (nowMs - pollingSuccessTimestampsMs.front()) > kSuccessRateWindowMs)
    {
        pollingSuccessTimestampsMs.removeFirst();
    }

    const double successHz =
        (static_cast<double>(pollingSuccessTimestampsMs.size()) * 1000.0) /
        static_cast<double>(kSuccessRateWindowMs);
    statusBarCoordinator.SetQuery(
        QString(trMain("РћРїСЂРѕСЃ: %1 Р“С†"))
            .arg(successHz, 0, 'f', 1)
    );
}

void MainWindow::resetPollingStats()
{
    pollingStatusCurrentAddr = -1;
    pollingStatusSuccessCount = 0;
    pollingStatusErrCount = 0;
    pollingStatusLastUiUpdateMs = 0;
    pollingStatsStartedMs = 0;
    pollingSuccessTimestampsMs.clear();
}

app::ui::presenters::WriteOperationsPresenter::SingleDeviceWriteContext
MainWindow::makeSingleDeviceWriteContext()
{
    return app::ui::presenters::WriteOperationsPresenter::SingleDeviceWriteContext{
        workflow,
        workflow.deviceAddr,
        ::ui::theme::kDefaultLife,
        [this](int index) { return sessionStateAt(index); },
        [](int) {},
        [](int, const domain::PrimarySettings&) {},
        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this](const QString& text) { setOperationPendingStatus(text); },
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
        emit dataSent(0, trMain("РћС€РёР±РєР°: COM-РїРѕСЂС‚ Р·Р°РєСЂС‹С‚"), false);
        return;
    }

    // Broadcast reset must be immediate even while polling is in WaitConnect/WaitResponse.
    operationQueue.Clear();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.resetWaitConnectState();
    pollCadenceController.Reset();
    handleResetAllDevicesMode();
}

void MainWindow::openTrendWindowForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const int baseAddr = pollBaseAddressCurrent;
    const int absoluteAddr = baseAddr + row;
    int sensorType = FLAG_CH4_TYPE;
    auto current = sgitemArr.at(row)->Result();
    if (current != nullptr)
        sensorType = current->Type.SensorType;

    auto* window = deviceWindowsFeature.EnsureTrendWindow(absoluteAddr, sensorType);
    if (current != nullptr)
        window->SetDeviceSerial(current->Snum);

    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::openSystemInfoWindowForRow(int row)
{
    if (!activate.HasAccess(app::core::access_keys::kSystemInfo))
        return;

    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const int baseAddr = pollBaseAddressCurrent;
    const int absoluteAddr = baseAddr + row;
    auto* window = deviceWindowsFeature.EnsureSystemInfoWindow(
        absoluteAddr,
        this,
        [this](int requestedAbsoluteAddr, app::ui::systeminfo::SystemInfoWindow::ContextAction action, QWidget* dialogParent) {
            handleSystemInfoContextAction(requestedAbsoluteAddr, action, dialogParent);
        });
    window->setActionPermissions(
        activate.HasAccess(app::core::access_keys::kCalibration),
        activate.HasAccess(app::core::access_keys::kLifeCounter),
        activate.HasAccess(app::core::access_keys::kLifeCounter));

    auto data = sgitemArr.at(row)->Result();
    if (data != nullptr)
    {
        updateOpenSystemInfoWindow(
            absoluteAddr,
            *data,
            sgitemArr.at(row)->Capabilities(),
            sgitemArr.at(row)->ProtocolName());
    }
    else
    {
        clearOpenSystemInfoWindow(absoluteAddr);
    }

    window->show();
    window->raise();
    window->activateWindow();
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

void MainWindow::syncOpenSystemInfoWindowsForActiveRange()
{
    const bool allowCalibration = activate.HasAccess(app::core::access_keys::kCalibration);
    const bool allowLifeCounter = activate.HasAccess(app::core::access_keys::kLifeCounter);
    const auto addresses = deviceWindowsFeature.OpenSystemInfoAddresses();
    for (const int absoluteAddr : addresses)
    {
        auto* window = deviceWindowsFeature.SystemInfoWindowAt(absoluteAddr);
        if (window == nullptr)
            continue;

        const bool inRange = isAbsoluteAddrInActivePollRange(absoluteAddr);
        window->setActionPermissions(
            inRange && allowCalibration,
            inRange && allowLifeCounter,
            inRange && allowLifeCounter);
    }
}

void MainWindow::updateOpenSystemInfoWindow(int absoluteAddr,
                                            const domain::SgitemData& data,
                                            const device::DeviceCapabilities& caps,
                                            const QString& protocolName)
{
    auto* window = deviceWindowsFeature.SystemInfoWindowAt(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    deviceWindowsFeature.PopulateSystemInfoTable(table, data, caps, protocolName);
    window->setDeviceSerial(data.Snum);
}

void MainWindow::clearOpenSystemInfoWindow(int absoluteAddr)
{
    auto* window = deviceWindowsFeature.SystemInfoWindowAt(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    deviceWindowsFeature.ClearSystemInfoTable(table);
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
        ? QString(trMain("РїСЂРёР±РѕСЂР° в„– %1 (SN %2)")).arg(requestedAbsoluteAddr).arg(serial)
        : QString(trMain("РїСЂРёР±РѕСЂР° в„– %1")).arg(requestedAbsoluteAddr);

    if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCalibration)
    {
        if (!activate.HasAccess(app::core::access_keys::kCalibration))
            return;
        if (!askConfirm(trMain("РЎР±СЂРѕСЃРёС‚СЊ РіСЂР°РґСѓРёСЂРѕРІРєСѓ ") + deviceLabel + "?"))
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
        if (!askConfirm(trMain("РЎР±СЂРѕСЃРёС‚СЊ СЃС‡РµС‚С‡РёРєРё ") + deviceLabel + "?"))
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
        if (!askConfirm(trMain("РЎР±СЂРѕСЃРёС‚СЊ РІСЂРµРјСЏ Р¶РёР·РЅРё ") + deviceLabel + "?"))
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

void MainWindow::appendTrendSample(int absoluteAddr, const domain::SgitemData& data)
{
    auto* window = deviceWindowsFeature.TrendWindowAt(absoluteAddr);
    if (window == nullptr)
        return;

    window->SetDeviceSerial(data.Snum);
    window->AppendSample(static_cast<double>(data.C),
                         static_cast<double>(data.U.toFloat()),
                         data.Type.SensorType,
                         data.iFlags.raw());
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

    openTrendWindowForRow(row);
}

void MainWindow::resetDeviceMenu(uint addr)
{
    operationQueue.Clear();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.resetWaitConnectState();
    pollCadenceController.Reset();
    const int row = static_cast<int>(addr) - pollBaseAddressCurrent;
    clearPreservedPollingVisualState(row);
    markPollingRowStale(row);
    redrawAllPollingTables();
    if (row >= 0)
    {
        updateSignalCell(ui->workModeTableWidget, row, static_cast<int>(addr));
        updateSignalCell(ui->calibrationTableWidget, row, static_cast<int>(addr));
    }
    const int operationId = allocateUiOperationId();
    enqueueOperation(app::workflow::Mode::ResetDevice, addr, operationId);
    progresswindow* _loading = new progresswindow(trMain("РЎР±СЂРѕСЃ РґР°С‚С‡РёРєРѕРІ"), 1, operationId, this);
    _loading->show();
}

void MainWindow::resetCalibrationMenu(uint absoluteAddr)
{
    const int index = static_cast<int>(absoluteAddr) - pollBaseAddressCurrent;
    if (index < 0 || index >= activePollDeviceCount() || index >= static_cast<int>(sgitemArr.size()))
        return;

    auto buff = sgitemArr.at(index)->Result();

    if(buff == nullptr) return;

    QString text = trMain("Р’С‹ СѓРІРµСЂРµРЅС‹, С‡С‚Рѕ С…РѕС‚РёС‚Рµ СЃР±СЂРѕСЃРёС‚СЊ РіСЂР°РґСѓРёСЂРѕРІРєСѓ РїСЂРёР±РѕСЂР° в„– %1?");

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
            trMain("РљРѕСЂСЂРµРєС‚РёСЂРѕРІРєР° С‚РµРјРїРµСЂР°С‚СѓСЂС‹"),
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
    app::ui::presenters::ResetPresenter::ResetDeviceContext context{
        workflow,
        baseAddr,
        static_cast<int>(sgitemArr.size()),
        kResetDeviceTimeoutTicks,
        [this](int index) { return sessionStateAt(index); },
        [this](int index) { disconnectSessionForReset(index); },
        [this](int index) { sgitemArr.at(index)->ResetDevice(); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); },
        [this](const QString& text) { setOperationPendingStatus(text); },
        [this]() { schedulePollingResumeDelay(); }
    };
    resetPresenter.TickResetDevice(context);
}

void MainWindow::handlePollingDataSuccess(int tabIndex,
                                          int baseAddr,
                                          QTableWidget* table,
                                          int index,
                                          const domain::SgitemData& data,
                                          const device::DeviceCapabilities& caps,
                                          bool deprecatedProtocol)
{
    const int absoluteAddr = baseAddr + index;
    clearPollingRowStale(index);
    clearPreservedPollingVisualState(index);
    markPollingAddrSuccess(absoluteAddr);
    recordPollSuccess(absoluteAddr);
    app::ui::presenters::PollViewPresenter::SuccessContext context{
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
        [this](int row, bool noReply) { setNoReplyRowFlag(row, noReply); },
        [this](int absoluteAddr, const domain::SgitemData& rowData, const device::DeviceCapabilities& rowCaps) {
            appendTrendSample(absoluteAddr, rowData);
            const int baseAddr = pollBaseAddressCurrent;
            const int rowIndex = absoluteAddr - baseAddr;
            const QString protocolName =
                (rowIndex >= 0 && rowIndex < static_cast<int>(sgitemArr.size()))
                    ? sgitemArr.at(rowIndex)->ProtocolName()
                    : QStringLiteral("UNKNOWN");
            updateOpenSystemInfoWindow(absoluteAddr, rowData, rowCaps, protocolName);
            app::ui::services::TempCompChartService::Context chartContext;
            chartContext.parent = this;
            chartContext.absoluteAddr = absoluteAddr;
            chartContext.portOpen = deviceBackend->IsPortOpen();
            chartContext.connected = true;
            chartContext.data = &rowData;
            chartContext.capabilities = rowCaps;
            chartContext.createIfMissing = false;
            tempCompChartService.ShowFromContext(chartContext);
        },
        [this]() { setResponseOk(); }
    };
    pollViewPresenter.ApplySuccess(context);
    updateSignalCell(ui->workModeTableWidget, index, absoluteAddr);
    updateSignalCell(ui->calibrationTableWidget, index, absoluteAddr);
    setPollingExchangeResultStatus(absoluteAddr, true);
}

void MainWindow::handleResetCalibrationMode()
{
    if (!prepareSingleDeviceWrite(true))
        return;

    app::ui::presenters::ResetPresenter::ResetCalibrationContext context{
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
        [this](const QString& text) { setOperationPendingStatus(text); }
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
    statusBarCoordinator.SetQuery(trMain("РЁРёСЂРѕРєРѕРІРµС‰Р°С‚РµР»СЊРЅС‹Р№ СЃР±СЂРѕСЃ РґР°С‚С‡РёРєРѕРІ"));
    clearAllPreservedPollingVisualState();
    markPollingRowsStaleForActiveRange();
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
    clearPollingRowStale(index);
    clearPreservedPollingVisualState(index);
    markPollingAddrNoReply(absoluteAddr);
    recordPollError(absoluteAddr);
    app::ui::presenters::PollViewPresenter::NoReplyContext context{
        baseAddr,
        index,
        table,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        [this](int row, bool noReply) { setNoReplyRowFlag(row, noReply); },
        [this](int absoluteAddr) { clearOpenSystemInfoWindow(absoluteAddr); },
        [this]() { setResponseNoReply(); }
    };
    pollViewPresenter.ApplyNoReply(context);
    updateSignalCell(ui->workModeTableWidget, index, absoluteAddr);
    updateSignalCell(ui->calibrationTableWidget, index, absoluteAddr);
    setPollingExchangeResultStatus(absoluteAddr, false);
}

void MainWindow::handlePollingAfterResponse(int tabIndex, int index)
{
    Q_UNUSED(index);
    app::ui::presenters::PollViewPresenter::AfterResponseContext context{
        tabIndex == Tabs::calibrationTab,
        [this]() { gasMixRadioButtons(); },
        [this]() {}
    };
    pollViewPresenter.ApplyAfterResponse(context);
}

app::ui::presenters::PollRowStylePresenter::RedrawContext
MainWindow::makePollingRowStyleContext(QTableWidget* table)
{
    return app::ui::presenters::PollRowStylePresenter::RedrawContext{
        table,
        workflow.pollIndex,
        [this](int index) {
            if (index >= 0 &&
                index < preservedPollingRowVisuals.size() &&
                preservedPollingRowVisuals[index])
            {
                auto state = preservedPollingRowStates[index];
                state.excluded = excluded.contains(index);
                return state;
            }
            return currentRowVisualState(index);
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
    app::ui::controllers::RangeOperationDispatcher::Context context{};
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
    app::ui::presenters::WriteOperationsPresenter::TempWriteContext context{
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

    app::ui::presenters::CalibrationWritePresenter::SingleCalibrationContext context{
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
    app::ui::presenters::CalibrationWritePresenter::BatchCalibrationContext context{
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
    if (primarySettingsUnifiedTable != nullptr &&
        watched == primarySettingsUnifiedTable->viewport() &&
        event != nullptr &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        updatePrimaryReadOverlayGeometry();
    }

    auto handlePrimarySpinSyncArming = [&](QSpinBox* spin, bool& armed) -> bool {
        if (spin == nullptr || watched != spin || event == nullptr)
            return false;

        switch (event->type())
        {
        case QEvent::KeyPress:
        {
            auto* keyEvent = static_cast<QKeyEvent*>(event);
            armed = (keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down);
            break;
        }
        case QEvent::KeyRelease:
        {
            auto* keyEvent = static_cast<QKeyEvent*>(event);
            if (keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down)
                armed = false;
            break;
        }
        case QEvent::MouseButtonPress:
        {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            const int x = mouseEvent->position().toPoint().x();
            armed = (x >= (spin->width() - kPrimarySpinButtonWidthPx));
            break;
        }
        case QEvent::MouseButtonRelease:
        case QEvent::FocusOut:
        case QEvent::Leave:
            armed = false;
            break;
        default:
            break;
        }

        return false;
    };

    if (handlePrimarySpinSyncArming(primaryAddrSpin, primaryAddrSpinSyncArmed))
        return false;
    if (handlePrimarySpinSyncArming(primarySerialSpin, primarySerialSpinSyncArmed))
        return false;

    const app::ui::controllers::HeaderDragSelectionController::Context context{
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

    app::ui::controllers::TabFlowCoordinator::Context context{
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
            markPollingRowsStaleForActiveRange();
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
            pollingProbeScheduler.ResetAll();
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
    clearAllPollingRowsStale();
    clearAllPreservedPollingVisualState();

    for(auto& sgitem : sgitemArr)
        sgitem->Disconnect();

    syncOpenSystemInfoWindowsForActiveRange();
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
    progresswindow* _loading = new progresswindow(trMain("Р“СЂР°РґСѓРёСЂРѕРІРєР° РґР°С‚С‡РёРєРѕРІ"), progressTotal, operationId, this);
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
    app::ui::controllers::PrimarySettingsCoordinator::WriteContext context;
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
    if (primarySettingsUnifiedTable == nullptr)
        return {};
    auto* item = primarySettingsUnifiedTable->item(row, 1);
    return item == nullptr ? QString() : item->text().trimmed();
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
            QString(trMain("<span style=\"color:#b26a00; font-weight:600;\">Р’С‹Р±РµСЂРёС‚Рµ СЃРµС‚РµРІРѕР№ Р°РґСЂРµСЃ РґР°С‚С‡РёРєР°</span>")));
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
                QString(trMain("<span style=\"color:#b42318; font-weight:600;\">Р—Р°РїСЂРѕСЃ Рє РґР°С‚С‡РёРєСѓ %1: РѕР±СЂС‹РІ</span>"))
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
        app::ui::controllers::PrimarySettingsCoordinator::ReadContext context;
        context.feature = &primarySettingsFeature;
        context.snapshot = snapshot;
        context.makeReadContext = [this](bool isDeprecated) {
            return makePrimarySettingsReadContext(isDeprecated);
        };
        context.onReadResult = [this](const app::features::primarysettings::PrimarySettingsFeature::ReadResult& result) {
            setResponseOk();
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
            QString(trMain("<span style=\"color:#b42318; font-weight:600;\">Р—Р°РїСЂРѕСЃ Рє РґР°С‚С‡РёРєСѓ %1: РѕР±СЂС‹РІ</span>"))
                .arg(targetAddr));
        return;
    }

    if (snapshot.state.Busy)
    {
        // Wait for the current connect/read step to finish before issuing the next command.
    }
    else if (!primaryReadIoIssued)
    {
        pulseStatusTx();
        if (!snapshot.state.Connected || !sameAddressSnapshot)
            session.Connect(static_cast<uint8_t>(targetAddr));
        else
            session.GetData();
        primaryReadIoIssued = true;
    }
    else if (!snapshot.state.Connected && targetAddr != 0)
    {
        pulseStatusTx();
        session.Connect(static_cast<uint8_t>(targetAddr));
    }
    else
    {
        pulseStatusTx();
        session.GetData();
    }

    QTimer::singleShot(80, this, [this, requestId, targetAddr, attemptsLeft]() {
        tryReadPrimarySettingsWithRetry(requestId, targetAddr, attemptsLeft - 1);
    });
}

void MainWindow::finalizePrimarySettingsRead()
{
    app::ui::controllers::PrimarySettingsCoordinator::FinalizeReadContext context;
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
    currentGasMixLabel->setText(trMain("РўРµРєСѓС‰РёР№ РџР“РЎ: ") + gasMixLabel(gasMix));
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    if (statusResponseLabel == nullptr)
        return;
    Q_UNUSED(success)
    if (statusQueryLabel != nullptr)
        statusBarCoordinator.SetQuery(text);
    QToolTip::showText(mapToGlobal(rect().center()), text, this, rect(), 1400);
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
    if (primarySettingsUnifiedTable == nullptr)
        return;

    const auto setPrimary = [this](int row, const QString& value) {
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };

    const bool methaneSelected = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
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
    if (primarySettingsUnifiedTable == nullptr)
    {
        settingsTableOk = false;
        return false;
    }

    QScopedValueRollback<bool> syncGuard(primarySettingsSyncInProgress, true);
    QSignalBlocker tableBlock(primarySettingsUnifiedTable);

    syncPrimarySettingsLegacyForVerification();

    auto itemAt = [this](int row) -> QTableWidgetItem* {
        return primarySettingsUnifiedTable == nullptr ? nullptr : primarySettingsUnifiedTable->item(row, 1);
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
    if (primarySettingsUnifiedTable == nullptr)
    {
        tempCompTableOk = false;
        return;
    }

    QScopedValueRollback<bool> syncGuard(primarySettingsSyncInProgress, true);
    QSignalBlocker tableBlock(primarySettingsUnifiedTable);

    auto itemAt = [this](int row) -> QTableWidgetItem* {
        return primarySettingsUnifiedTable->item(row, 1);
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
    app::ui::presenters::SettingsTempCompPresenter::Context context{};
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

    // РџСЂРѕРІРµСЂРєР° РІРѕР·СЂР°СЃС‚Р°СЋС‰РµР№ РїРѕСЃР»РµРґРѕРІР°С‚РµР»СЊРЅРѕСЃС‚Рё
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

    // РџСЂРѕРІРµСЂРєР° РІРѕР·СЂР°СЃС‚Р°СЋС‰РµР№ РїРѕСЃР»РµРґРѕРІР°С‚РµР»СЊРЅРѕСЃС‚Рё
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
            ui->actionStart->setToolTip(trMain("РћСЃС‚Р°РЅРѕРІРёС‚СЊ"));
            for (auto& sgitem : sgitemArr)
            {
                sgitem->OpenProtocol(false);
                sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
            }

            workflow.currentMode = app::workflow::Mode::SendRequestData;
            pollCadenceController.Reset();
            resetPollingStats();
            resetSignalStats();
            noReplyRows.fill(false);
            clearAllPollingRowsStale();
            clearAllPreservedPollingVisualState();
            pollingProbeScheduler.ResetAll();
            ui->actionResetDevices->setVisible(true);
            ui->actionSettings->setEnabled(false);
            ui->actionLicenseKey->setEnabled(false);
            statusBarCoordinator.SetPort(mySettings->PortName);
            if (statusIoWidget != nullptr)
                statusIoWidget->setVisible(true);
            statusRxLastActivityMs = 0;
            statusTxLastActivityMs = 0;
            updateStatusIoIndicators();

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
            if (statusIoWidget != nullptr)
                statusIoWidget->setVisible(false);
            statusBarCoordinator.SetQuery(trMain("РћС€РёР±РєР° РѕС‚РєСЂС‹С‚РёСЏ РїРѕСЂС‚Р°"));
            QMessageBox::critical(this, nullptr, trMain("РћС€РёР±РєР° РѕС‚РєСЂС‹С‚РёСЏ РїРѕСЂС‚Р°"), QMessageBox::Ok);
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
        ui->actionStart->setToolTip(trMain("Р—Р°РїСѓСЃС‚РёС‚СЊ"));
        for (auto& sgitem : sgitemArr)
            sgitem->CloseProtocol();

        ui->actionResetDevices->setVisible(false);
        ui->tabWidget->setVisible(false);
        ui->actionSettings->setEnabled(true);
        ui->actionLicenseKey->setEnabled(true);
        statusBarCoordinator.ClearPort();
        statusBarCoordinator.ClearAll();
        if (statusIoWidget != nullptr)
            statusIoWidget->setVisible(false);
        resetPollingStats();
        statusRxLastActivityMs = 0;
        statusTxLastActivityMs = 0;
        if (statusRxIndicator != nullptr)
            statusRxIndicator->setState(false);
        if (statusTxIndicator != nullptr)
            statusTxIndicator->setState(false);
        pollCadenceController.Reset();
        resetSignalStats();
        noReplyRows.fill(false);
        clearAllPollingRowsStale();
        clearAllPreservedPollingVisualState();
        pollingProbeScheduler.ResetAll();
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
        statusBarCoordinator.SetQuery(trMain("РћР¶РёРґР°РЅРёРµ COM-РїРѕСЂС‚Р° ") + mySettings->PortName);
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
    statusBarCoordinator.SetQuery(trMain("COM-РїРѕСЂС‚ РІРѕСЃСЃС‚Р°РЅРѕРІР»РµРЅ: ") + mySettings->PortName);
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

    pollingProbeScheduler.ResetAll();
    workflow.state.connectProbeBudget = 0;
    workflow.state.transientNoReplyBudget = 0;
    resetSignalStats();
    emitDataSentForCurrentOperation(trMain("РЁРёСЂРѕРєРѕРІРµС‰Р°С‚РµР»СЊРЅС‹Р№ СЃР±СЂРѕСЃ РІСЃРµС… РґР°С‚С‡РёРєРѕРІ"), true);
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
    if (!primaryReadInProgress)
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
    if ((tooltipNowMs - signalTooltipLastRefreshMs) >= kSignalTooltipRefreshIntervalMs)
    {
        signalTooltipLastRefreshMs = tooltipNowMs;
        refreshSignalTooltipsForCurrentRange();
        refreshVisibleSignalTooltipAtCursor();
    }
}

app::ui::controllers::PollEngineController::SettingsContext
MainWindow::makeSettingsTickContext(bool portOpen, bool settingsTabActive, int index, int addr)
{
    return app::ui::controllers::PollEngineController::SettingsContext{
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

            app::ui::presenters::SettingsPresenter::Context context{
                *sgitemArr.at(sessionIndex),
                workflow,
                newSettings,
                newTCompSettings,
                writeTempCompAfterPrimary,
                sessionIndex,
                targetAddr,
                [this](bool success) { emitVerifyDataForCurrentOperation(success); },
                [this]() { setResponseOk(); },
                [this]() { setResponseNoReply(); },
                [this]() { setResponseNA(); },
                [this]() { pulseStatusTx(); },
                {},
                [](int) {},
                [this](const QString& text) { statusBarCoordinator.SetQuery(text); }
            };
            settingsPresenter.Tick(context);
        },
        [this]() { refreshActionButtonsState(); }
    };
}

app::ui::controllers::PollEngineController::RangeContext
MainWindow::makeInactiveRangeTickContext(bool portOpen)
{
    return app::ui::controllers::PollEngineController::RangeContext{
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

app::ui::controllers::PollEngineController::RangeContext
MainWindow::makeActiveRangeTickContext(bool portOpen, int tabIndex)
{
    const int activeDeviceCount = activePollDeviceCount();
    const int activeMaxIndex = activeDeviceCount - 1;
    workflow.normalizePollIndex(activeMaxIndex);
    const int addr = pollBaseAddressCurrent;
    auto* table = tabIndex == Tabs::workModeTab ? ui->workModeTableWidget : ui->calibrationTableWidget;

    return app::ui::controllers::PollEngineController::RangeContext{
        portOpen,
        true,
        workflow,
        operationQueue,
        operationQueuePresenter,
        pollCadenceController,
        [this, tabIndex, addr, table, activeDeviceCount, activeMaxIndex]() {
            resetPollingPriorityForNonPolledAddrs(addr, activeDeviceCount);
            app::ui::presenters::PollPresenter::Context context{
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
                    setPollingIdleStatus();
                    setResponseNA();
                },
                [this](int index) { return currentRowVisualState(index).stale; },
                [this, addr, activeDeviceCount](int index) {
                    return shouldDeferPollingAddrInRange(addr + index, addr, activeDeviceCount);
                },
                [this, addr](int index) { consumeDeferredPollingAddr(addr + index); },
                [this, table, addr](int index) {
                    onPollingAddrScheduled(addr + index);
                    redrawPollingRows(table);
                },
                [this](int absoluteAddr) { setPollingExchangePendingStatus(absoluteAddr, "connect"); },
                [this](int absoluteAddr) {
                    recordPollRequestIssued(absoluteAddr);
                    setPollingExchangePendingStatus(absoluteAddr, "request");
                },
                [this, tabIndex, addr, table](int index,
                                              const domain::SgitemData& data,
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
    statusRxLastActivityMs = 0;
    statusTxLastActivityMs = 0;
    if (statusRxIndicator != nullptr)
        statusRxIndicator->setState(false);
    if (statusTxIndicator != nullptr)
        statusTxIndicator->setState(false);

    operationQueue.Clear();

    deviceWindowsFeature.CloseAll();

    for (auto& sgitem : sgitemArr)
        sgitem->CloseProtocol();
    if (deviceBackend != nullptr && deviceBackend->IsPortOpen())
        deviceBackend->ClosePort();

    QMainWindow::closeEvent(event);
}
} // namespace app::ui
















