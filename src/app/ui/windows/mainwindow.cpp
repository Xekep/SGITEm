#include "app/ui/windows/mainwindow.h"
#include "ui_mainwindow.h"
#include "app/ui/windowchrome.h"
#include "app/core/chart.h"
#include "app/core/accesskeys.h"
#include "app/presentation/presenters/devicecontextmenupresenter.h"
#include "build_version.h"
#include <QCloseEvent>
#include <QMouseEvent>
#include <QFontMetrics>
#include <QStatusBar>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStyledItemDelegate>
#include <algorithm>
#include <QSignalBlocker>
#include <QScopedValueRollback>

namespace app::ui
{
app::core::Settings* mySettings;
app::core::Activate& activate = app::core::Activate::Instance();
int currentGasMix = GasMixTable::GasMix1;

namespace
{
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
    return value == UiDeviceClass::Industrial ? "Промышленный" : "Бытовой";
}

QString toLabel(UiSensorType value)
{
    return value == UiSensorType::CO ? "CO" : "CH4";
}

QString toLabel(UiValveMode value)
{
    return value == UiValveMode::WithoutValve ? "Без клапана" : "С клапаном";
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
} // namespace

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    lastTabIndex = ui->tabWidget->currentIndex();
    windowchrome::applyNoMaximizeButtons(this, true);

    deviceBackend = std::make_unique<device::DeviceBackend>();
    for (int i = 0; i < kDeviceSessionCount; i++)
        sgitemArr.push_back(std::make_unique<device::ThreadedDeviceSession>(*deviceBackend, i));
    noReplyRows.fill(false, kWorkDeviceCount);

    timer1 = new QTimer(this);
    timer2 = new QTimer(this);

    timer1->start(kSettingsTimerIntervalMs);
    timer2->start(kPollDriverTickMs);
    pollingController.Reset();

    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->workModeTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->calibrationTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->methaneTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->methaneTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);

    if (ui->calibrationTableWidget->columnCount() < 6)
    {
        ui->calibrationTableWidget->setColumnCount(6);
        ui->calibrationTableWidget->setHorizontalHeaderLabels(
            QStringList() << "Тип" << "Заводской N" << "Напряжение" << "Концентрация" << "Темп." << "Пороги");
    }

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
    alignColumnCenter(ui->workModeTableWidget, 0);
    alignColumnCenter(ui->workModeTableWidget, 1);
    alignColumnCenter(ui->workModeTableWidget, 2);
    alignColumnCenter(ui->workModeTableWidget, 3);
    alignColumnCenter(ui->workModeTableWidget, 4);
    alignColumnCenter(ui->workModeTableWidget, 5);
    alignColumnCenter(ui->workModeTableWidget, 6);
    alignColumnCenter(ui->calibrationTableWidget, 0);
    alignColumnCenter(ui->calibrationTableWidget, 1);
    alignColumnCenter(ui->calibrationTableWidget, 2);
    alignColumnCenter(ui->calibrationTableWidget, 3);
    alignColumnCenter(ui->calibrationTableWidget, 4);
    alignColumnCenter(ui->calibrationTableWidget, 5);

    const QString noSelectionVisual =
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }";
    ui->workModeTableWidget->setStyleSheet(noSelectionVisual);
    ui->calibrationTableWidget->setStyleSheet(noSelectionVisual);
    ui->calibrationTableWidget->setItemDelegate(new NoSelectionPaintDelegate(ui->calibrationTableWidget));

    connect(timer1, SIGNAL(timeout()), SLOT(timerOverflow1()));
    connect(timer2, SIGNAL(timeout()), SLOT(timerOverflow2()));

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

    ui->workModeTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->workModeTableWidget, SIGNAL(customContextMenuRequested(QPoint)), SLOT(workTableMenu(QPoint)));
    connect(ui->workModeTableWidget->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollRow(int)));
    ui->workModeTableWidget->verticalHeader()->viewport()->installEventFilter(this);
    ui->workModeTableWidget->verticalHeader()->setToolTip(
        "Клик: включить/исключить строку из опроса. Протяжка мышью по номерам: исключить диапазон.");
    connect(ui->workModeTableWidget, SIGNAL(cellDoubleClicked(int,int)), SLOT(workOrCalibTableDoubleClicked(int,int)));
    ui->calibrationTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->calibrationTableWidget, SIGNAL(customContextMenuRequested(QPoint)), SLOT(calibrationTableMenu(QPoint)));
    connect(ui->calibrationTableWidget->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollRow(int)));
    ui->calibrationTableWidget->verticalHeader()->viewport()->installEventFilter(this);
    ui->calibrationTableWidget->verticalHeader()->setToolTip(
        "Клик: включить/исключить строку из опроса. Протяжка мышью по номерам: исключить диапазон.");
    connect(ui->calibrationTableWidget, SIGNAL(cellDoubleClicked(int,int)), SLOT(workOrCalibTableDoubleClicked(int,int)));

    settTab = ui->tabWidget->widget(0);
    workTab = ui->tabWidget->widget(1);
    calibTab = ui->tabWidget->widget(2);

    activate.ActivateKeyFile();
    registered();

    initUI();
    readSettingsFile();
    initHotkeys();
    ui->calibrateSelectedButton->setText("Градуировать");
    ui->calibrateSelectedButton->setToolTip("Градуировать датчики текущим ПГС");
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
    connect(this, &MainWindow::dataSent, this, &MainWindow::showActionResultToast);

    if (primarySensorCombo != nullptr && primarySensorCombo->currentIndex() < 0)
        primarySensorCombo->setCurrentIndex(0);
    typeGasDetector();
    verifyTempCompTab();
}


void MainWindow::registered()
{
    ui->tabWidget->blockSignals(true);
    ui->tabWidget->clear();
    ui->tabWidget->insertTab(Tabs::workModeTab, workTab, "Рабочий режим");
    ui->tabWidget->insertTab(Tabs::settingsTab, settTab, "Первичные настройки");
    ui->tabWidget->insertTab(Tabs::calibrationTab,
                            activate.GetKeyInfo(app::core::access_keys::kCalibration) ? calibTab : new QWidget(), "Градуировка");
    ui->tabWidget->setTabEnabled(Tabs::calibrationTab, activate.GetKeyInfo(app::core::access_keys::kCalibration));

    const bool registeredUser = activate.IsRegistered();
    ui->lifeCounterSpinBox->setVisible(registeredUser && activate.GetKeyInfo(app::core::access_keys::kLifeCounter));
    ui->lifeCounterLabel->setVisible(registeredUser && activate.GetKeyInfo(app::core::access_keys::kLifeCounter));
    ui->defaultLifeButton->setVisible(registeredUser && activate.GetKeyInfo(app::core::access_keys::kLifeCounter));
    ui->resetCheckBox->setVisible(registeredUser && activate.GetKeyInfo(app::core::access_keys::kCalibration) && activate.GetKeyInfo(app::core::access_keys::kTempComp));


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
    auto* item = table->itemAt(pos);
    if (item == nullptr)
        return;
    uint index = item->row();
    if (index >= static_cast<uint>(sgitemArr.size()))
        return;
    uint addr = index + pollBaseAddressCurrent;

    if(!sgitemArr.at(index)->GetState().Connected) return;

    auto buff = sgitemArr.at(index)->Result();

    if(!excluded.contains(index) && buff != nullptr)
    {
        app::ui::presenters::DeviceContextMenuPresenter::WorkMenuContext context;
        context.serial = buff->Snum;
        context.canShowSystemInfo = activate.GetKeyInfo(app::core::access_keys::kSystemInfo);

        const auto action = app::ui::presenters::DeviceContextMenuPresenter::ShowWorkMenu(
            this, table, pos, context);
        if (!action.has_value())
            return;

        switch (*action)
        {
        case app::ui::presenters::DeviceContextMenuPresenter::WorkAction::ShowSystemInfo:
            openSystemInfoWindowForRow(static_cast<int>(index));
            break;
        case app::ui::presenters::DeviceContextMenuPresenter::WorkAction::ResetDevice:
            resetDeviceMenu(addr);
            break;
        }
    }
}

void MainWindow::calibrationTableMenu(QPoint pos)
{
    QTableWidget* table = ui->calibrationTableWidget;
    auto* item = table->itemAt(pos);
    if (item == nullptr)
        return;
    uint index = item->row();
    if (index >= static_cast<uint>(sgitemArr.size()))
        return;
    uint addr = index + pollBaseAddressCurrent;

    if (excluded.contains(static_cast<int>(index)))
        return;

    if (!table->selectionModel()->isRowSelected(static_cast<int>(index), QModelIndex()))
    {
        table->clearSelection();
        table->selectRow(static_cast<int>(index));
    }

    if(!sgitemArr.at(index)->GetState().Connected) return;

    auto buff = sgitemArr.at(index)->Result();

    if(!excluded.contains(index) && buff != nullptr)
    {
        int pgsNumber = 1;
        if (currentGasMix == GasMixTable::GasMix2)
            pgsNumber = 2;
        else if (currentGasMix == GasMixTable::GasMix3)
            pgsNumber = 3;

        const bool hideCalibrateByPgs =
            (buff->Type.SensorType == FLAG_CO_TYPE && currentGasMix == GasMixTable::GasMix3);

        app::ui::presenters::DeviceContextMenuPresenter::CalibrationMenuContext context;
        context.serial = buff->Snum;
        context.pgsNumber = pgsNumber;
        context.showCalibrateByPgs = !hideCalibrateByPgs;
        context.canShowSystemInfo = activate.GetKeyInfo(app::core::access_keys::kSystemInfo);

        const auto action = app::ui::presenters::DeviceContextMenuPresenter::ShowCalibrationMenu(
            this, table, pos, context);
        if (!action.has_value())
            return;

        switch (*action)
        {
        case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::CalibrateCurrentPgs:
            calibrateAll();
            break;
        case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetCalibration:
            resetCalibrationMenu(index);
            break;
        case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ShowSystemInfo:
            openSystemInfoWindowForRow(static_cast<int>(index));
            break;
        case app::ui::presenters::DeviceContextMenuPresenter::CalibrationAction::ResetDevice:
            resetDeviceMenu(addr);
            break;
        }
    }
}


void MainWindow::initUI()
{
    ui->tabWidget->setVisible(false);
    ui->actionResetDevices->setVisible(false);

    ui->toolBar->toggleViewAction()->setEnabled(false);
    ui->statusBar->setSizeGripEnabled(false);
    this->setWindowTitle(QString("Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]")
                         .arg(VERSION_MAJOR)
                         .arg(VERSION_MINOR)
                         .arg(VERSION_MICRO)
                         .arg(VERSION_BUILD));

    queryStatus = new QLabel();
    queryStatus->setMinimumWidth(220);
    responseStatus = new QLabel();
    responseStatus->setMinimumWidth(85);
    currPort = new QLabel();
    currPort->setMinimumWidth(80);
    QWidget * widget = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(8);
    layout->addWidget(queryStatus, 0, Qt::AlignCenter);
    layout->addWidget(responseStatus, 0, Qt::AlignCenter);
    layout->addWidget(currPort, 0, Qt::AlignCenter);
    ui->statusBar->addWidget(widget, 1);
    statusBarPresenter.Bind(queryStatus, responseStatus);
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
    addressControlSettingsLabel = new QLabel("Адрес настраиваемого прибора:", settingsPage);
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
    addressControlPollLabel = new QLabel("Кол-во опрашиваемых:", pollPage);
    addressControlPollSpin = new QSpinBox(pollPage);
    addressControlPollSpin->setRange(1, 247);
    addressControlPollSpin->setMinimumWidth(74);
    addressControlPollSpin->setToolTip(QString());
    addressControlRangeLabel = new QLabel("Диапазон опроса: 1-12", pollPage);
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
        refreshAddressControlPanel();
    });

    connect(addressControlLeftButton, &QPushButton::clicked, this, [this]() {
        const int activeCount = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
        const int minBase = 1;
        const int maxBase = std::max(1, 247 - (activeCount - 1));
        pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent - 1, minBase, maxBase);
        addrSpinChanged(pollBaseAddressCurrent);
    });

    connect(addressControlRightButton, &QPushButton::clicked, this, [this]() {
        const int activeCount = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
        const int minBase = 1;
        const int maxBase = std::max(1, 247 - (activeCount - 1));
        pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent + 1, minBase, maxBase);
        addrSpinChanged(pollBaseAddressCurrent);
    });

    refreshAddressControlPanel();
}

int MainWindow::activePollDeviceCountForTab(int tabIndex) const
{
    Q_UNUSED(tabIndex);
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    return std::clamp(pollDeviceCountCurrent, 1, maxCount);
}

void MainWindow::applyPolledDeviceCountToTables()
{
    const int count = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
    pollDeviceCountCurrent = count;

    for (int row = 0; row < kWorkDeviceCount; ++row)
    {
        const bool active = row < count;
        ui->workModeTableWidget->setRowHidden(row, !active);
        if (row < ui->calibrationTableWidget->rowCount())
            ui->calibrationTableWidget->setRowHidden(row, !active);

        if (!active && !excluded.contains(row))
            excluded.append(row);

        if (row >= count && row < noReplyRows.size())
            noReplyRows[row] = false;
    }

    workTableResetVHeader();
    calibTableResetVHeader();
    rowsColorRedraw(ui->workModeTableWidget);
    rowsColorRedraw(ui->calibrationTableWidget);
    syncExcludedRowInteractivity();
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
        addressControlSettingsLabel->setText("Адрес настраиваемого прибора:");
    if (addressControlPollLabel != nullptr)
        addressControlPollLabel->setText("Кол-во опрашиваемых:");

    addressControlSettingsSpin->setRange(0, 247);
    addressControlSettingsSpin->setValue(settingsAddressCurrent);

    const int activeCount = activePollDeviceCountForTab(tabIndex);
    const int maxCount = std::min(kWorkDeviceCount, kCalibrationDeviceCount);
    const int maxBase = std::max(1, 247 - (activeCount - 1));
    addressControlPollSpin->setRange(1, maxCount);
    addressControlPollSpin->setValue(activeCount);
    pollBaseAddressCurrent = std::clamp(pollBaseAddressCurrent, 1, maxBase);
    const int pollEnd = pollBaseAddressCurrent + activeCount - 1;
    addressControlRangeLabel->setText(QString("Диапазон опроса: %1-%2")
                                          .arg(pollBaseAddressCurrent)
                                          .arg(pollEnd));
    addressControlRangeLabel->setToolTip(QString("Текущий диапазон: %1-%2")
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

    auto* workGroup = new QGroupBox("Рабочий режим", ui->workModeTab);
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

    auto* primaryGroup = new QGroupBox("Первичные настройки", ui->primarySettingsTab);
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
    primarySettingsUnifiedTable->setHorizontalHeaderLabels(QStringList() << "Параметр" << "Значение");

    const QStringList labels = {
        "Версия ПО",
        "Сетевой номер",
        "Заводской номер",
        "Порог 1",
        "Порог 2",
        "Перегрузка",
        "Класс прибора",
        "Тип прибора",
        "Работа с клапаном",
        "Темп. порог 1",
        "Темп. порог 2",
        "ТК темп. 1",
        "ТК темп. 2",
        "ТК темп. 3",
        "ТК коэфф. 1",
        "ТК коэфф. 2",
        "ТК коэфф. 3",
        "ТК коэфф. 4"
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
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowAddress, 1, primaryAddrSpin);
    primaryAddrSpinLastValue = primaryAddrSpin->value();
    connect(primaryAddrSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primaryAddrSpinLastValue;
        primaryAddrSpinLastValue = value;
        if (!primarySpinPairSyncInProgress && (delta == 1 || delta == -1) && primarySerialSpin != nullptr)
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
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowSerial, 1, primarySerialSpin);
    primarySerialSpinLastValue = primarySerialSpin->value();
    connect(primarySerialSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primarySerialSpinLastValue;
        primarySerialSpinLastValue = value;
        if (!primarySpinPairSyncInProgress && (delta == 1 || delta == -1) && primaryAddrSpin != nullptr)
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
    primaryClassCombo->addItem("Бытовой", static_cast<int>(UiDeviceClass::Domestic));
    primaryClassCombo->addItem("Промышленный", static_cast<int>(UiDeviceClass::Industrial));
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
    primaryValveCombo->addItem("С клапаном", static_cast<int>(UiValveMode::WithValve));
    primaryValveCombo->addItem("Без клапана", static_cast<int>(UiValveMode::WithoutValve));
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

    primarySettingsUnifiedTable->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(primarySettingsUnifiedTable, &QTableWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (primarySettingsUnifiedTable == nullptr)
            return;

        auto* item = primarySettingsUnifiedTable->itemAt(pos);
        if (item == nullptr)
            return;

        const int row = item->row();
        if (row < kPrimaryRowTCompTemp1 || row > kPrimaryRowTCompCoeff4 || primarySettingsUnifiedTable->isRowHidden(row))
            return;

        QMenu menu(primarySettingsUnifiedTable);
        QAction* showChartAction = menu.addAction("Показать график ТК");
        QAction* selectedAction = menu.exec(primarySettingsUnifiedTable->viewport()->mapToGlobal(pos));
        if (selectedAction == showChartAction)
            showTempCompChartFromContext();
    });

    primarySettingsUnifiedTable->setMinimumHeight(380);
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
    const bool hasSN = activate.GetKeyInfo(app::core::access_keys::kSerialNumber);
    const bool hasThresholds = activate.GetKeyInfo(app::core::access_keys::kThresholds);
    const bool hasTempThresholds = activate.GetKeyInfo(app::core::access_keys::kTempThresholds);
    const bool hasTempComp = activate.GetKeyInfo(app::core::access_keys::kTempComp);
    const bool hasDeviceClass = activate.GetKeyInfo(app::core::access_keys::kDeviceClass);
    const bool hasSensorType = activate.GetKeyInfo(app::core::access_keys::kSensorType);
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
    if (methaneSelected && activate.GetKeyInfo(app::core::access_keys::kTempComp))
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

    auto* calibGroup = new QGroupBox("Градуировка", ui->calibrationTab);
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
    ui->setGasMix1RadioButton->setText("ПГС 1");
    ui->setGasMix2RadioButton->setText("ПГС 2");
    ui->setGasMix3RadioButton->setText("ПГС 3");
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

    currentGasMixLabel = new QLabel("Текущий ПГС: ПГС 1", pgsPanel);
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
    const int activeCount = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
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

    if (exclude)
    {
        if (!excluded.contains(row))
            excluded.append(row);
        if (row < ui->workModeTableWidget->rowCount())
        {
            clearRow(ui->workModeTableWidget, row);
            setRowColor(ui->workModeTableWidget, row, ::ui::theme::kDisabled);
        }
        if (row < ui->calibrationTableWidget->rowCount())
        {
            clearRow(ui->calibrationTableWidget, row);
            setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kDisabled);
        }
    }
    else
    {
        excluded.removeAll(row);
        if (row < ui->workModeTableWidget->rowCount())
            setRowColor(ui->workModeTableWidget, row, ::ui::theme::kNormal);
        if (row < ui->calibrationTableWidget->rowCount())
            setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kNormal);
    }
}

bool MainWindow::hasAnyPolledConnectedDevice()
{
    const int activeCount = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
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
    const int activeCount = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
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
    const int activeCount = activePollDeviceCountForTab(Tabs::calibrationTab);
    int polledEligibleCount = 0;
    for (int row = 0; row < activeCount && row < static_cast<int>(sgitemArr.size()); ++row)
    {
        if (isCalibrationEligibleRow(row))
            ++polledEligibleCount;
    }

    const bool useSelectedRows = selectedRowsCount > 1;
    ui->calibrateSelectedButton->setText(useSelectedRows
                                         ? "Градуировать выбранные"
                                         : "Градуировать опрашиваемые");

    const int targetCount = useSelectedRows ? eligibleSelectedCount : polledEligibleCount;
    const bool enabled = calibTableOk && enabledByGas && targetCount > 0;
    ui->calibrateSelectedButton->setEnabled(enabled);

    if (!calibTableOk)
        ui->calibrateSelectedButton->setToolTip("Проверьте значения ПГС в таблицах: есть ошибки ввода.");
    else if (!hasConnectedPolled)
        ui->calibrateSelectedButton->setToolTip("Нет опрашиваемых датчиков для градуировки.");
    else
    {
        QString pgs = "ПГС 1";
        if (currentGasMix == GasMixTable::GasMix2)
            pgs = "ПГС 2";
        else if (currentGasMix == GasMixTable::GasMix3)
            pgs = "ПГС 3";

        if (useSelectedRows)
            ui->calibrateSelectedButton->setToolTip("Градуировать выбранные датчики " + pgs);
        else
            ui->calibrateSelectedButton->setToolTip("Градуировать опрашиваемые датчики " + pgs);
    }
}

void MainWindow::updateCalibrateSelectedActionState()
{
    refreshActionButtonsState();
}

void MainWindow::setResponseOk()
{
    statusBarPresenter.SetOk();
}

void MainWindow::setResponseNoReply()
{
    statusBarPresenter.SetNoReply();
}

void MainWindow::setResponseNA()
{
    statusBarPresenter.SetNA();
}

void MainWindow::setOperationPendingStatus(const QString& text)
{
    statusBarPresenter.SetPending(text);
}

app::ui::presenters::WriteOperationsPresenter::SingleDeviceWriteContext
MainWindow::makeSingleDeviceWriteContext()
{
    return app::ui::presenters::WriteOperationsPresenter::SingleDeviceWriteContext{
        workflow,
        workflow.deviceAddr,
        ::ui::theme::kDefaultLife,
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { return sgitemArr.at(index)->IsDeprecatedProtocol(); },
        [](int) {},
        [](int, const domain::PrimarySettings&) {},
        [this](bool success) { verifyData(success); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this](const QString& text) { setOperationPendingStatus(text); }
    };
}

bool MainWindow::prepareSingleDeviceWrite(bool requireExclusiveWindow)
{
    if (workflow.deviceAddr >= static_cast<uint32_t>(sgitemArr.size()))
    {
        verifyData(false);
        releaseExclusiveWriteWindow();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        workflow.pollIndex = 0;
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
        dataSent("Ошибка: COM-порт закрыт", false);
        return;
    }

    // Broadcast reset must be immediate even while polling is in WaitConnect/WaitResponse.
    operationQueue.Clear();
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    workflow.state.waitConnectTicks = 0;
    pollingController.Reset();
    handleResetAllDevicesMode();
}

void MainWindow::openTrendWindowForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const int baseAddr = pollBaseAddressCurrent;
    const int absoluteAddr = baseAddr + row;
    auto window = trendWindows.value(absoluteAddr);
    if (window == nullptr)
    {
        int sensorType = FLAG_CH4_TYPE;
        auto current = sgitemArr.at(row)->Result();
        if (current != nullptr)
            sensorType = current->Type.SensorType;

        window = new app::ui::trend::TrendWindow(absoluteAddr, sensorType, nullptr);
        window->setAttribute(Qt::WA_DeleteOnClose);
        trendWindows.insert(absoluteAddr, window);
        connect(window, &QObject::destroyed, this, [this, absoluteAddr]() {
            trendWindows.remove(absoluteAddr);
        });
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::openSystemInfoWindowForRow(int row)
{
    if (!activate.GetKeyInfo(app::core::access_keys::kSystemInfo))
        return;

    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const int baseAddr = pollBaseAddressCurrent;
    const int absoluteAddr = baseAddr + row;
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
    {
        window = new app::ui::systeminfo::SystemInfoWindow(absoluteAddr, this);
        window->setAttribute(Qt::WA_DeleteOnClose);
        connect(window, &app::ui::systeminfo::SystemInfoWindow::contextActionRequested,
                this,
                [this, window](int requestedAbsoluteAddr, app::ui::systeminfo::SystemInfoWindow::ContextAction action) {
                    handleSystemInfoContextAction(requestedAbsoluteAddr, action, window);
                });
        systemInfoWindows.insert(absoluteAddr, window);
        connect(window, &QObject::destroyed, this, [this, absoluteAddr]() {
            systemInfoWindows.remove(absoluteAddr);
        });
    }
    window->setActionPermissions(
        activate.GetKeyInfo(app::core::access_keys::kCalibration),
        activate.GetKeyInfo(app::core::access_keys::kLifeCounter),
        activate.GetKeyInfo(app::core::access_keys::kLifeCounter));

    auto data = sgitemArr.at(row)->Result();
    if (data != nullptr)
    {
        updateOpenSystemInfoWindow(absoluteAddr, *data, sgitemArr.at(row)->Capabilities());
    }
    else
    {
        clearOpenSystemInfoWindow(absoluteAddr);
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::updateOpenSystemInfoWindow(int absoluteAddr,
                                            const domain::SgitemData& data,
                                            const device::DeviceCapabilities& caps)
{
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    const int baseAddr = pollBaseAddressCurrent;
    const int index = absoluteAddr - baseAddr;
    QString protocolName = "UNKNOWN";
    if (index >= 0 && index < static_cast<int>(sgitemArr.size()))
    {
        protocolName = sgitemArr.at(index)->ProtocolName();
    }

    populateSystemInfoTable(table, data, caps, protocolName);
    window->setDeviceSerial(data.Snum);
}

void MainWindow::clearOpenSystemInfoWindow(int absoluteAddr)
{
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    clearSystemInfoTable(table);
}

void MainWindow::handleSystemInfoContextAction(
    int requestedAbsoluteAddr,
    app::ui::systeminfo::SystemInfoWindow::ContextAction action,
    QWidget* dialogParent)
{
    const int baseAddr = pollBaseAddressCurrent;
    const int index = requestedAbsoluteAddr - baseAddr;
    if (index < 0 || index >= kWorkDeviceCount)
    {
        dataSent("Адрес датчика вне диапазона текущего опроса", false);
        return;
    }

    QWidget* parentWindow = dialogParent != nullptr ? dialogParent : this;
    const auto askConfirm = [parentWindow](const QString& text) {
        return QMessageBox::question(parentWindow, nullptr, text, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok;
    };

    auto currentData = sgitemArr.at(index)->Result();
    const uint serial = currentData != nullptr ? currentData->Snum : 0;
    const QString deviceLabel = serial != 0
        ? QString("прибора № %1 (SN %2)").arg(requestedAbsoluteAddr).arg(serial)
        : QString("прибора № %1").arg(requestedAbsoluteAddr);

    if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCalibration)
    {
        if (!activate.GetKeyInfo(app::core::access_keys::kCalibration))
            return;
        if (!askConfirm("Сбросить градуировку " + deviceLabel + "?"))
            return;
        enqueueOperation(app::workflow::Mode::ResetCalibration, static_cast<uint32_t>(index));
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetCounters)
    {
        if (!activate.GetKeyInfo(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm("Сбросить счетчики " + deviceLabel + "?"))
            return;
        enqueueOperation(app::workflow::Mode::ResetCounters, static_cast<uint32_t>(index));
    }
    else if (action == app::ui::systeminfo::SystemInfoWindow::ContextAction::ResetLifetime)
    {
        if (!activate.GetKeyInfo(app::core::access_keys::kLifeCounter))
            return;
        if (!askConfirm("Сбросить время жизни " + deviceLabel + "?"))
            return;
        enqueueOperation(app::workflow::Mode::ResetTempData, static_cast<uint32_t>(index));
    }
    else
    {
        return;
    }

    auto* loading = new LoadingWindow(this);
    loading->show();
}

void MainWindow::appendTrendSample(int absoluteAddr, const domain::SgitemData& data)
{
    auto window = trendWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    window->AppendSample(static_cast<double>(data.C),
                         static_cast<double>(data.U.toFloat()),
                         data.Type.SensorType,
                         data.iFlags.raw());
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
    enqueueOperation(app::workflow::Mode::ResetDevice, addr);
    progresswindow* _loading = new progresswindow("Сброс датчиков", 1,this);
    _loading->show();
}

void MainWindow::resetCalibrationMenu(uint addr)
{
    auto buff = sgitemArr.at(addr)->Result();

    if(buff == nullptr) return;

    QString text = "Вы уверены, что хотите сбросить градуировку прибора № %1?";

    int r = QMessageBox::question(this, nullptr, text.arg(buff->Snum),
                                  QMessageBox::Ok, QMessageBox::Cancel);
    if(r == QMessageBox::Ok)
    {
        enqueueOperation(app::workflow::Mode::ResetCalibration, addr);
        LoadingWindow* _loading = new LoadingWindow(this);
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
        enqueueOperation(app::workflow::Mode::WriteTempData);
        progresswindow* _loading = new progresswindow(
            "Корректировка температуры",
            kCalibrationDeviceCount - excludedInCalibrationRange,
            this);
        _loading->show();
    }
}

void MainWindow::resetWriteCalibAllState()
{
    workflow.resetWriteCalibAllState();
    calibrationTargetRowsInProgress.clear();
    if (selectionCalibrationInProgress)
    {
        excluded = excludedBackupForSelection;
        excludedBackupForSelection.clear();
        selectionCalibrationInProgress = false;
        if (ui->tabWidget->currentIndex() == Tabs::workModeTab)
            rowsColorRedraw(ui->workModeTableWidget);
        else if (ui->tabWidget->currentIndex() == Tabs::calibrationTab)
            rowsColorRedraw(ui->calibrationTableWidget);
        syncExcludedRowInteractivity();
        gasMixRadioButtons();
    }
}

void MainWindow::handleResetDeviceMode(int baseAddr)
{
    app::ui::presenters::ResetPresenter::ResetDeviceContext context{
        workflow,
        baseAddr,
        static_cast<int>(sgitemArr.size()),
        kResetDeviceTimeoutTicks,
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { sgitemArr.at(index)->ResetDevice(); },
        [this](const QString& text, bool success) { dataSent(text, success); },
        [this]() { emit endDataSending(); },
        [this](const QString& text) { setOperationPendingStatus(text); }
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
    app::ui::presenters::PollingViewPresenter::SuccessContext context{
        tabIndex == Tabs::workModeTab,
        tabIndex == Tabs::calibrationTab,
        activate.GetKeyInfo(app::core::access_keys::kTempComp),
        tempCompTableOk,
        deprecatedProtocol,
        baseAddr,
        index,
        table,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        data,
        caps,
        [this](int row, bool noReply) {
            if (row >= 0 && row < noReplyRows.size())
                noReplyRows[row] = noReply;
        },
        [this](int absoluteAddr, const domain::SgitemData& rowData, const device::DeviceCapabilities& rowCaps) {
            appendTrendSample(absoluteAddr, rowData);
            updateOpenSystemInfoWindow(absoluteAddr, rowData, rowCaps);
        },
        [this]() { setResponseOk(); }
    };
    pollingViewPresenter.ApplySuccess(context);
}

void MainWindow::handleResetCalibrationMode()
{
    app::ui::presenters::ResetPresenter::ResetCalibrationContext context{
        workflow,
        static_cast<int>(sgitemArr.size()),
        kResetCalibrationDrainTicks,
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { sgitemArr.at(index)->Disconnect(); },
        [this]() { return isBusIdle(); },
        [this](int index) { sgitemArr.at(index)->ResetCalibration(); },
        [this](bool success) { verifyData(success); },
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
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    queryStatus->setText("Широковещательный сброс датчиков");
    deviceBackend->ResetDeviceBroadcast();
    for (auto& sgitem : sgitemArr)
        sgitem->Disconnect();
    noReplyRows.fill(false);
    dataSent("Широковещательный сброс всех датчиков", true);
    emit endDataSending();
}

void MainWindow::handlePollingNoReply(int baseAddr, QTableWidget* table, int index)
{
    app::ui::presenters::PollingViewPresenter::NoReplyContext context{
        baseAddr,
        index,
        table,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        [this](int row, bool noReply) {
            if (row >= 0 && row < noReplyRows.size())
                noReplyRows[row] = noReply;
        },
        [this](int absoluteAddr) { clearOpenSystemInfoWindow(absoluteAddr); },
        [this]() { setResponseNoReply(); }
    };
    pollingViewPresenter.ApplyNoReply(context);
}

void MainWindow::handlePollingAfterResponse(int tabIndex, int index)
{
    Q_UNUSED(index);
    app::ui::presenters::PollingViewPresenter::AfterResponseContext context{
        tabIndex == Tabs::calibrationTab,
        [this]() { gasMixRadioButtons(); },
        [this]() { statusBarPresenter.ClearQuery(); }
    };
    pollingViewPresenter.ApplyAfterResponse(context);
}

void MainWindow::runPollingFlowForActiveTab(int tabIndex,
                                            int addr,
                                            QTableWidget* table,
                                            int activeDeviceCount,
                                            int activeMaxIndex)
{
    app::ui::presenters::PollingPresenter::Context flowContext{
        workflow,
        pollingController,
        excluded,
        activeDeviceCount,
        activeMaxIndex,
        addr,
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this, addr](int index) { sgitemArr.at(index)->Connect(addr + index); },
        [this](int index) { sgitemArr.at(index)->GetData(); },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int index) { return sgitemArr.at(index)->Capabilities(); },
        [this](int index) { return sgitemArr.at(index)->IsDeprecatedProtocol(); },
        [this]() { refreshActionButtonsState(); },
        [this]() {
            statusBarPresenter.ClearQuery();
            setResponseNA();
        },
        [this, table](int) { rowsColorRedraw(table); },
        [this](int absoluteAddr) {
            setOperationPendingStatus("Подключение к датчику " + QString::number(absoluteAddr));
        },
        [this](int absoluteAddr) {
            setOperationPendingStatus("Запрос отправлен к датчику " + QString::number(absoluteAddr));
        },
        [this, tabIndex, addr, table](int index, const domain::SgitemData& data, const device::DeviceCapabilities& caps, bool deprecated) {
            handlePollingDataSuccess(tabIndex, addr, table, index, data, caps, deprecated);
        },
        [this, addr, table](int index) { handlePollingNoReply(addr, table, index); },
        [this, tabIndex](int index) { handlePollingAfterResponse(tabIndex, index); }
    };
    pollingPresenter.Tick(flowContext);
}

void MainWindow::handleRangeOperationMode(int addr)
{
    switch (workflow.currentMode)
    {
    case app::workflow::Mode::ResetDevice:
        handleResetDeviceMode(addr);
        break;
    case app::workflow::Mode::WriteTempData:
        handleWriteTempDataMode(addr);
        break;
    case app::workflow::Mode::ResetCalibration:
        handleResetCalibrationMode();
        break;
    case app::workflow::Mode::ResetCounters:
        handleResetCountersMode();
        break;
    case app::workflow::Mode::ResetTempData:
        handleResetLifetimeMode();
        break;
    case app::workflow::Mode::WaitWriteOk:
        handleWaitWriteOkMode();
        break;
    case app::workflow::Mode::WriteCalib:
        handleWriteCalibMode();
        break;
    case app::workflow::Mode::WriteCalibAll:
        handleWriteCalibAllMode(addr);
        break;
    case app::workflow::Mode::ResetAllDevices:
        handleResetAllDevicesMode();
        break;
    default:
        break;
    }
}

void MainWindow::handleWriteTempDataMode(int addr)
{
    app::ui::presenters::WriteOperationsPresenter::TempWriteContext context{
        workflow,
        excluded,
        activePollDeviceCountForTab(Tabs::calibrationTab),
        addr,
        ui->TempSpinBox->value(),
        [this](int index) { return sgitemArr.at(index)->GetState().Connected; },
        [this](int index) { return sgitemArr.at(index)->IsDeprecatedProtocol(); },
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { sgitemArr.at(index)->GetData(); },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int index, int8_t temp) { sgitemArr.at(index)->SetTempCorr(temp); },
        [this](const QString& text, bool success) { dataSent(text, success); },
        [this]() { emit endDataSending(); }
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
        currentGasMix,
        static_cast<uint>(activate.GetOrgID()),
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { sgitemArr.at(index)->GetData(); },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int sensorType) { return gasMixValuesForSensor(sensorType); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings1(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings2(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings3(value, orgId); },
        [this](bool success) { verifyData(success); }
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
        activePollDeviceCountForTab(Tabs::calibrationTab),
        addr,
        currentGasMix,
        static_cast<uint>(activate.GetOrgID()),
        [this](int index) { return sgitemArr.at(index)->GetState(); },
        [this](int index) { sgitemArr.at(index)->GetData(); },
        [this](int index) { return sgitemArr.at(index)->Result(); },
        [this](int sensorType) { return gasMixValuesForSensor(sensorType); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings1(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings2(value, orgId); },
        [this](int index, numeric::fixed value, uint orgId) { sgitemArr.at(index)->SetGasMixSettings3(value, orgId); },
        [this](const QString& text, bool success) { dataSent(text, success); },
        [this]() { emit endDataSending(); }
    };
    calibrationWritePresenter.TickBatch(context);
}

void MainWindow::togglePollRow(int row)
{
    if (suppressNextHeaderClick)
    {
        suppressNextHeaderClick = false;
        return;
    }

    const int maxRowsForTab = activePollDeviceCountForTab(ui->tabWidget->currentIndex());
    if (row < 0 || row >= maxRowsForTab)
        return;

    const bool nowExcluded = !excluded.contains(row);
    setRowExcluded(row, nowExcluded);

    const int tabIndex = ui->tabWidget->currentIndex();
    if (tabIndex == Tabs::workModeTab)
        rowsColorRedraw(ui->workModeTableWidget);
    else if (tabIndex == Tabs::calibrationTab)
        rowsColorRedraw(ui->calibrationTableWidget);
    syncExcludedRowInteractivity();

    if (tabIndex == Tabs::calibrationTab)
        gasMixRadioButtons();
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    QHeaderView* header = nullptr;
    if (watched == ui->workModeTableWidget->verticalHeader()->viewport())
        header = ui->workModeTableWidget->verticalHeader();
    else if (watched == ui->calibrationTableWidget->verticalHeader()->viewport())
        header = ui->calibrationTableWidget->verticalHeader();
    if (header == nullptr)
        return QMainWindow::eventFilter(watched, event);

    if (event->type() == QEvent::MouseButtonPress)
    {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton)
        {
            const int row = header->logicalIndexAt(me->position().toPoint());
            const int maxRowsForHeader = activePollDeviceCountForTab(
                header == ui->calibrationTableWidget->verticalHeader() ? Tabs::calibrationTab : Tabs::workModeTab);
            if (row >= 0 && row < maxRowsForHeader)
            {
                // Drop stale suppression state when a new explicit header click starts.
                suppressNextHeaderClick = false;
                headerDragSelectionActive = true;
                headerDragStartRow = row;
                headerDragEndRow = row;
                activeHeaderForDrag = header;
            }
        }
    }
    else if (event->type() == QEvent::MouseMove)
    {
        if (headerDragSelectionActive && activeHeaderForDrag == header)
        {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->buttons() & Qt::LeftButton)
            {
                const int row = header->logicalIndexAt(me->position().toPoint());
                const int maxRowsForHeader = activePollDeviceCountForTab(
                    header == ui->calibrationTableWidget->verticalHeader() ? Tabs::calibrationTab : Tabs::workModeTab);
                if (row >= 0 && row < maxRowsForHeader)
                    headerDragEndRow = row;
            }
        }
    }
    else if (event->type() == QEvent::MouseButtonRelease)
    {
        auto* me = static_cast<QMouseEvent*>(event);
        if (headerDragSelectionActive && activeHeaderForDrag == header && me->button() == Qt::LeftButton)
        {
            const int start = std::min(headerDragStartRow, headerDragEndRow);
            const int end = std::max(headerDragStartRow, headerDragEndRow);
            headerDragSelectionActive = false;
            activeHeaderForDrag = nullptr;

            if (start >= 0 && end >= 0 && end - start >= 1)
            {
                suppressNextHeaderClick = true;
                for (int row = start; row <= end; ++row)
                    setRowExcluded(row, true);

                const int tabIndex = ui->tabWidget->currentIndex();
                if (tabIndex == Tabs::workModeTab)
                    rowsColorRedraw(ui->workModeTableWidget);
                else if (tabIndex == Tabs::calibrationTab)
                    rowsColorRedraw(ui->calibrationTableWidget);
                syncExcludedRowInteractivity();
                if (tabIndex == Tabs::calibrationTab)
                    gasMixRadioButtons();
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::tabChanged(int index)
{
    const bool previousWasPollingTab =
        (lastTabIndex == Tabs::workModeTab || lastTabIndex == Tabs::calibrationTab);
    const bool currentIsPollingTab =
        (index == Tabs::workModeTab || index == Tabs::calibrationTab);
    const bool switchingBetweenPollingTabs =
        previousWasPollingTab && currentIsPollingTab && lastTabIndex != index;

    if(index == Tabs::workModeTab || index == Tabs::calibrationTab)
    {
        sgitemArr.at(kDedicatedDeviceSessionIndex)->Disconnect();
    }

    QTableWidget* table;
    switch(index)
    {
        case Tabs::workModeTab:
            table = ui->workModeTableWidget;
            workTableResetVHeader(false);
            if (!switchingBetweenPollingTabs)
            {
                workflow.currentMode = app::workflow::Mode::SendRequestData;
                pollingController.Reset();
            }
            timer2->start(kPollDriverTickMs);
            break;
        case Tabs::calibrationTab:
            table = ui->calibrationTableWidget;
            calibTableResetVHeader(false);
            if (!switchingBetweenPollingTabs)
            {
                workflow.currentMode = app::workflow::Mode::SendRequestData;
                pollingController.Reset();
            }
            timer2->start(kPollDriverTickMs);
            break;
        default:
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            refreshAddressControlPanel();
            refreshActionButtonsState();
            lastTabIndex = index;
            return;
            break;
    }

    if (!switchingBetweenPollingTabs)
    {
        noReplyRows.fill(false);
        for (int i = 0; i < table->rowCount(); i++)
            clearRow(table, i);

        workflow.pollIndex = 0;
    }

    rowsColorRedraw(table);
    if(index == Tabs::workModeTab || index == Tabs::calibrationTab)
        syncExcludedRowInteractivity();
    applyPolledDeviceCountToTables();
    if(index == Tabs::calibrationTab)
        gasMixRadioButtons();
    refreshAddressControlPanel();
    refreshActionButtonsState();
    lastTabIndex = index;
}

void MainWindow::workTableResetVHeader(bool clear)
{
    int row = pollBaseAddressCurrent;
    for(int i = 0; i < ui->workModeTableWidget->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        auto* headerItem = ui->workModeTableWidget->verticalHeaderItem(i);
        if (headerItem != nullptr)
            headerItem->setText(str);
    }
}
void MainWindow::calibTableResetVHeader(bool clear)
{
    int row = pollBaseAddressCurrent;
    for(int i = 0; i < ui->calibrationTableWidget->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        auto* headerItem = ui->calibrationTableWidget->verticalHeaderItem(i);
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

    for(auto& sgitem : sgitemArr)
        sgitem->Disconnect();

    tabChanged(ui->tabWidget->currentIndex());

    workTableResetVHeader();
    calibTableResetVHeader();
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

    QVector<int> targetRows;
    calibrationTargetRowsInProgress.clear();
    if (selectedRowsRaw.size() > 1)
    {
        targetRows = selectedRowsEligible;
        calibrationTargetRowsInProgress = targetRows;
    }
    else
    {
        const int activeCount = activePollDeviceCountForTab(Tabs::calibrationTab);
        for (int row = 0; row < activeCount && row < kCalibrationDeviceCount; ++row)
        {
            if (isCalibrationEligibleRow(row))
                targetRows.append(row);
        }
    }

    if (targetRows.isEmpty())
        return;

    excludedBackupForSelection = excluded;
    selectionCalibrationInProgress = true;
    excluded.clear();
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (!targetRows.contains(i))
            excluded.append(i);
    }

    progresswindow* _loading = new progresswindow("Градуировка датчиков", targetRows.count(), this);
    _loading->show();
    resetWriteCalibAllState();
    enqueueOperation(app::workflow::Mode::WriteCalibAll);
}

void MainWindow::writeButton()
{
    LoadingWindow* _loading = new LoadingWindow(this);
    _loading->show();
    if(ui->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        settingsTableOk = verifySettingsTab();
        if (!settingsTableOk)
        {
            verifyData(false);
            return;
        }

        newSettings.flags = {};
        const auto primaryText = [this](int row) -> QString {
            if (primarySettingsUnifiedTable == nullptr)
                return {};
            auto* item = primarySettingsUnifiedTable->item(row, 1);
            return item == nullptr ? QString() : item->text().trimmed();
        };
        auto toFixed = [](const QString& value) -> numeric::fixed {
            try
            {
                return numeric::fixed(value.toStdString());
            }
            catch(...)
            {
                return numeric::fixed(0);
            }
        };
        bool okAddr = false;
        const int parsedAddr = QLocale::c().toInt(primaryText(kPrimaryRowAddress), &okAddr);
        bool okSn = false;
        const int parsedSn = QLocale::c().toInt(primaryText(kPrimaryRowSerial), &okSn);
        bool okTp1 = false;
        const int parsedTp1 = QLocale::c().toInt(primaryText(kPrimaryRowTempThreshold1), &okTp1);
        bool okTp2 = false;
        const int parsedTp2 = QLocale::c().toInt(primaryText(kPrimaryRowTempThreshold2), &okTp2);

        if (!activate.IsRegistered())
        {
            newSettings.Nnum = okAddr ? parsedAddr : 0;
            newSettings.Valv = toProtocolValve(valveModeFromCombo(primaryValveCombo));
            newSettings.flags.Valve = true;
            enqueueOperation(app::workflow::Mode::WriteSettings);
            return;
        }


        if(activate.GetKeyInfo(app::core::access_keys::kLifeCounter))
        {
            newSettings.Livecnt = ui->lifeCounterSpinBox->value();
            newSettings.flags.LiveCounter = true;
        }

        newSettings.Valv = toProtocolValve(valveModeFromCombo(primaryValveCombo));
        newSettings.flags.Valve = true;

        newSettings.Nnum = okAddr ? parsedAddr : 0;
        if(activate.GetKeyInfo(app::core::access_keys::kSerialNumber))
        {
            newSettings.Snum = okSn ? parsedSn : 0;
            newSettings.flags.SerialNumber = true;
        }

        if(activate.GetKeyInfo(app::core::access_keys::kThresholds))
        {
            newSettings.P1 = toFixed(primaryText(kPrimaryRowThreshold1));
            newSettings.P2 = toFixed(primaryText(kPrimaryRowThreshold2));
            newSettings.Pr = toFixed(primaryText(kPrimaryRowOverload));
            newSettings.flags.Thresholds = true;
        }

        if(activate.GetKeyInfo(app::core::access_keys::kTempThresholds))
        {
            newSettings.tP1 = okTp1 ? parsedTp1 : 0;
            newSettings.tP2 = okTp2 ? parsedTp2 : 0;
            newSettings.flags.TempThresholds = true;
        }
        if(activate.GetKeyInfo(app::core::access_keys::kSensorType))
        {
            newSettings.Type.SensorType = toProtocolSensorType(sensorTypeFromCombo(primarySensorCombo));
            newSettings.flags.SensorType = true;
        }

        if(activate.GetKeyInfo(app::core::access_keys::kDeviceClass))
        {
            newSettings.Type.DeviceClass = toProtocolDeviceClass(deviceClassFromCombo(primaryClassCombo));
            newSettings.flags.DeviceClass = true;
        }

        if(ui->resetCheckBox->isChecked() &&
           activate.GetKeyInfo(app::core::access_keys::kCalibration) &&
           activate.GetKeyInfo(app::core::access_keys::kTempComp))
        {
             newSettings.flags.ResetCalibration = true;
             newSettings.flags.ResetTCompensation = true;
             newSettings.flags.ResetCounters = true;
             newSettings.flags.ResetTempCorr = true;
        }

        writeTempCompAfterPrimary = false;
        if (activate.GetKeyInfo(app::core::access_keys::kTempComp) &&
            sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4 &&
            tempCompTableOk)
        {
            newTCompSettings.temp1 = QLocale::c().toInt(primaryText(kPrimaryRowTCompTemp1));
            newTCompSettings.temp2 = QLocale::c().toInt(primaryText(kPrimaryRowTCompTemp2));
            newTCompSettings.temp3 = QLocale::c().toInt(primaryText(kPrimaryRowTCompTemp3));
            newTCompSettings.tempC1 = toFixed(primaryText(kPrimaryRowTCompCoeff1));
            newTCompSettings.tempC2 = toFixed(primaryText(kPrimaryRowTCompCoeff2));
            newTCompSettings.tempC3 = toFixed(primaryText(kPrimaryRowTCompCoeff3));
            newTCompSettings.tempC4 = toFixed(primaryText(kPrimaryRowTCompCoeff4));
            writeTempCompAfterPrimary = true;
        }

        enqueueOperation(app::workflow::Mode::WriteSettings);
    }
    else
    {
        enqueueOperation(app::workflow::Mode::WriteCalib, sender()->property("row").toUInt());
    }
}

void MainWindow::enqueueOperation(app::workflow::Mode mode, std::optional<uint32_t> deviceAddr)
{
    operationQueue.Enqueue({mode, deviceAddr});
}

void MainWindow::showTempCompChartFromContext()
{
    if (!deviceBackend->IsPortOpen())
    {
        QMessageBox::information(this, nullptr, "Порт не открыт. Запустите опрос.");
        return;
    }

    const int index = kDedicatedDeviceSessionIndex;
    const auto state = sgitemArr.at(index)->GetState();
    auto buff = sgitemArr.at(index)->Result();
    if (!state.Connected || buff == nullptr)
    {
        QMessageBox::information(this, nullptr, "Нет данных для построения графика ТК. Сначала прочитайте настройки.");
        return;
    }

    const auto caps = sgitemArr.at(index)->Capabilities();
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool ch4 = buff->Type.SensorType == FLAG_CH4_TYPE;
    const bool noErr = buff->PGS0 != 0 && buff->PGS1 != 0;

    std::vector<app::core::points_arr> arr;
    if (hasTempComp && ch4 && noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-buff->B1 / buff->A1, 0);
        points.points << QPointF(buff->uPGS0, buff->PGS0);
        points.points << QPointF(buff->uPGS1, buff->PGS1);
        points.points << QPointF(buff->uPGS2, buff->PGS2);
        points.color = Qt::black;
        points.name = "CH4";
        arr.push_back(points);
    }
    else if (noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-buff->B1 / buff->A1, 0);
        points.points << QPointF(buff->uPGS0, buff->PGS0);
        points.points << QPointF(buff->uPGS1, buff->PGS1);
        points.color = Qt::black;
        points.name = "CO";
        arr.push_back(points);
    }

    if (arr.empty())
    {
        QMessageBox::information(this, nullptr, "Недостаточно данных для построения графика ТК.");
        return;
    }

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    windowchrome::applyNoMaximizeButtons(dialog, false);
    dialog->setWindowTitle("График ТК");
    dialog->resize(640, 420);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* axesLabel = new QLabel("Ось X: Напряжение U (В), ось Y: Концентрация C", dialog);
    axesLabel->setStyleSheet("color: #444;");
    layout->addWidget(axesLabel);

    QString coeffText;
    if (ch4 && hasTempComp)
    {
        coeffText = QString("Коэфф.: A1=%1, B1=%2, A2=%3, B2=%4")
                        .arg(QString::fromStdString(buff->A1.toString(4)))
                        .arg(QString::fromStdString(buff->B1.toString(4)))
                        .arg(QString::fromStdString(buff->A2.toString(4)))
                        .arg(QString::fromStdString(buff->B2.toString(4)));
    }
    else
    {
        coeffText = QString("Коэфф.: A1=%1, B1=%2")
                        .arg(QString::fromStdString(buff->A1.toString(4)))
                        .arg(QString::fromStdString(buff->B1.toString(4)));
    }
    auto* coeffLabel = new QLabel(coeffText, dialog);
    coeffLabel->setStyleSheet("color: #444;");
    layout->addWidget(coeffLabel);

    auto* plotHost = new QWidget(dialog);
    layout->addWidget(plotHost, 1);

    auto* popupChart = new app::core::Chart(plotHost);
    popupChart->Clear();
    for (const auto& points : arr)
        popupChart->AddLine(points);
    popupChart->SetToolTip(ch4 ? "Характеристика Метан" : "Характеристика Монооксид углерода");
    popupChart->SetVisible(true);

    dialog->show();
}

void MainWindow::readSettingsButton()
{
    int index = kDedicatedDeviceSessionIndex;
    const auto snapshot = sgitemArr.at(index)->Snapshot();
    if (snapshot.state.Busy || !snapshot.state.Connected || !snapshot.state.NoError)
        return;

    const auto& buff = snapshot.data;
    const auto& caps = snapshot.capabilities;
    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    const bool hasTempComp = caps.supportsTempCompWrite && !snapshot.isDeprecatedProtocol;
    auto setPrimary = [this](int row, const QString& value) {
        if (primarySettingsUnifiedTable == nullptr)
            return;
        auto* item = primarySettingsUnifiedTable->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };
    auto fixedToPrimary = [](const domain::SgitemData& d,
                             numeric::fixed value,
                             domain::SgitemData::ParseError parseError) {
        return d.HasParseError(parseError)
            ? QStringLiteral("NaN")
            : QString::fromStdString(value.toString(4));
    };

    if (buff != nullptr)
    {
        if (hasExtendedInfo)
            primaryVersionText = QString("%1.%2.%3").arg(buff->vMaj).arg(buff->vMin).arg(buff->vBuild);
        else
            primaryVersionText = QString("%1.%2 (limited)").arg(buff->vMaj).arg(buff->vMin);
        setPrimary(kPrimaryRowVersion, primaryVersionText);
        setPrimary(kPrimaryRowAddress, QString::number(buff->Nnum));
        setPrimary(kPrimaryRowSerial, QString::number(buff->Snum));
        setPrimary(kPrimaryRowThreshold1, fixedToPrimary(*buff, buff->P1, domain::SgitemData::ParseErrorP1));
        setPrimary(kPrimaryRowThreshold2, fixedToPrimary(*buff, buff->P2, domain::SgitemData::ParseErrorP2));
        setPrimary(kPrimaryRowOverload, fixedToPrimary(*buff, buff->Pr, domain::SgitemData::ParseErrorPr));

        ui->lifeCounterSpinBox->setValue(buff->Livecnt);

        if (primaryValveCombo != nullptr)
            primaryValveCombo->setCurrentIndex(buff->Valv ? 0 : 1);

        if (primaryClassCombo != nullptr)
            primaryClassCombo->setCurrentIndex(buff->Type.DeviceClass == FLAG_DOMESTIC ? 0 : 1);

        if (primarySensorCombo != nullptr)
            primarySensorCombo->setCurrentIndex(buff->Type.SensorType == FLAG_CO_TYPE ? 1 : 0);

        if (hasTempThresholds)
        {
            setPrimary(kPrimaryRowTempThreshold1, QString::number(buff->tP1));
            setPrimary(kPrimaryRowTempThreshold2, QString::number(buff->tP2));
        }
        else
        {
            setPrimary(kPrimaryRowTempThreshold1, QString::number(40));
            setPrimary(kPrimaryRowTempThreshold2, QString::number(70));
        }

        if (sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4)
        {
            if (hasTempComp)
            {
                setPrimary(kPrimaryRowTCompTemp1, QString::number(buff->tcT0));
                setPrimary(kPrimaryRowTCompTemp2, QString::number(buff->tcT1));
                setPrimary(kPrimaryRowTCompTemp3, QString::number(buff->tcT2));
                setPrimary(kPrimaryRowTCompCoeff1, QString::fromStdString(buff->tcC0.toString(4)));
                setPrimary(kPrimaryRowTCompCoeff2, QString::fromStdString(buff->tcC1.toString(4)));
                setPrimary(kPrimaryRowTCompCoeff3, QString::fromStdString(buff->tcC2.toString(4)));
                setPrimary(kPrimaryRowTCompCoeff4, QString::fromStdString(buff->tcC3.toString(4)));
            }
            else
            {
                setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
                setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
                setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
                setPrimary(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
                setPrimary(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
                setPrimary(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
                setPrimary(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));
            }
        }

        syncPrimarySettingsUnifiedFromLegacy();
        verifyTempCompTab();
        settingsTabChanged();
    }
    else
    {
        primaryVersionText = "n/a";
        setPrimary(kPrimaryRowVersion, "n/a");
        setPrimary(kPrimaryRowAddress, "0");
        setPrimary(kPrimaryRowSerial, "0");
        setPrimary(kPrimaryRowThreshold1, "0");
        setPrimary(kPrimaryRowThreshold2, "0");
        setPrimary(kPrimaryRowOverload, "0");
        setPrimary(kPrimaryRowTempThreshold1, "0");
        setPrimary(kPrimaryRowTempThreshold2, "0");
        setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        setPrimary(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
        setPrimary(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));
        syncPrimarySettingsUnifiedFromLegacy();
        verifyTempCompTab();
        settingsTabChanged();
    }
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
    mySettings = new app::core::Settings();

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

    QString pgs = "ПГС 1";
    if (gasMix == GasMixTable::GasMix2)
        pgs = "ПГС 2";
    else if (gasMix == GasMixTable::GasMix3)
        pgs = "ПГС 3";

    currentGasMixLabel->setText("Текущий ПГС: " + pgs);
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    if (responseStatus == nullptr)
        return;
    Q_UNUSED(success)
    if (queryStatus != nullptr)
        queryStatus->setText(text);
    QToolTip::showText(mapToGlobal(rect().center()), text, this, rect(), 1400);
}

bool MainWindow::isBusIdle()
{
    if (deviceBackend == nullptr)
        return true;
    return !deviceBackend->IsAnySessionBusy(static_cast<int>(sgitemArr.size()));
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
        workflow.state.waitConnectTicks = 0;
        return false;
    }

    if (!isBusIdle())
    {
        ++workflow.state.waitConnectTicks;
        return false;
    }

    workflow.state.waitConnectTicks = 0;
    return true;
}

void MainWindow::releaseExclusiveWriteWindow()
{
    exclusiveWriteWindowActive = false;
    exclusiveWriteWindowTarget = -1;
    workflow.state.waitConnectTicks = 0;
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
    auto parseInt = [&](int row, int min, int max, bool* outOk = nullptr) -> int {
        bool ok = false;
        const int value = QLocale::c().toInt(textAt(row), &ok);
        ok = ok && value >= min && value <= max;
        setRowColor(row, ok ? ::ui::theme::kNormal : ::ui::theme::kError);
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };
    auto parseFixed = [&](int row, bool* outOk = nullptr) -> numeric::fixed {
        bool ok = true;
        numeric::fixed value = 0;
        try
        {
            value = numeric::fixed(textAt(row).toStdString());
            ok = value >= 0;
        }
        catch(...)
        {
            ok = false;
        }
        setRowColor(row, ok ? ::ui::theme::kNormal : ::ui::theme::kError);
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };

    if (!activate.IsRegistered())
    {
        bool okAddrOnly = false;
        parseInt(kPrimaryRowAddress, 0, 247, &okAddrOnly);
        setRowColor(kPrimaryRowValveMode, ::ui::theme::kNormal);
        const bool valveOk = (primaryValveCombo == nullptr ||
                              (valveModeFromCombo(primaryValveCombo) == UiValveMode::WithValve ||
                               valveModeFromCombo(primaryValveCombo) == UiValveMode::WithoutValve));
        settingsTableOk = okAddrOnly && valveOk;
        tempCompTableOk = true;
        return settingsTableOk;
    }

    bool ok = true;

    bool okAddr = false;
    parseInt(kPrimaryRowAddress, 0, 247, &okAddr);
    ok &= okAddr;

    if (activate.GetKeyInfo(app::core::access_keys::kSerialNumber))
    {
        bool okSn = false;
        parseInt(kPrimaryRowSerial, 0, 65535, &okSn);
        ok &= okSn;
    }
    else
    {
        setRowColor(kPrimaryRowSerial, ::ui::theme::kNormal);
    }

    if (activate.GetKeyInfo(app::core::access_keys::kThresholds))
    {
        bool okP1 = false;
        bool okP2 = false;
        bool okPr = false;
        const numeric::fixed p1 = parseFixed(kPrimaryRowThreshold1, &okP1);
        const numeric::fixed p2 = parseFixed(kPrimaryRowThreshold2, &okP2);
        const numeric::fixed pr = parseFixed(kPrimaryRowOverload, &okPr);
        const bool monotonic = okP1 && okP2 && okPr && p1 < p2 && p2 < pr;
        if (!monotonic)
        {
            setRowColor(kPrimaryRowThreshold1, ::ui::theme::kError);
            setRowColor(kPrimaryRowThreshold2, ::ui::theme::kError);
            setRowColor(kPrimaryRowOverload, ::ui::theme::kError);
        }
        ok &= monotonic;
    }
    else
    {
        setRowColor(kPrimaryRowThreshold1, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowThreshold2, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowOverload, ::ui::theme::kNormal);
    }

    ok &= (primaryValveCombo == nullptr ||
           (valveModeFromCombo(primaryValveCombo) == UiValveMode::WithValve ||
            valveModeFromCombo(primaryValveCombo) == UiValveMode::WithoutValve));
    if (activate.GetKeyInfo(app::core::access_keys::kDeviceClass))
        ok &= (primaryClassCombo != nullptr &&
               (deviceClassFromCombo(primaryClassCombo) == UiDeviceClass::Domestic ||
                deviceClassFromCombo(primaryClassCombo) == UiDeviceClass::Industrial));
    if (activate.GetKeyInfo(app::core::access_keys::kSensorType))
        ok &= (primarySensorCombo != nullptr &&
               (sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4 ||
                sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CO));

    const bool methane = sensorTypeFromCombo(primarySensorCombo) == UiSensorType::CH4;
    if (methane && activate.GetKeyInfo(app::core::access_keys::kTempThresholds))
    {
        bool okT1 = false;
        bool okT2 = false;
        const int t1 = parseInt(kPrimaryRowTempThreshold1, -127, 127, &okT1);
        const int t2 = parseInt(kPrimaryRowTempThreshold2, -127, 127, &okT2);
        const bool tempThresholdOk = okT1 && okT2 && t1 < t2;
        if (!tempThresholdOk)
        {
            setRowColor(kPrimaryRowTempThreshold1, ::ui::theme::kError);
            setRowColor(kPrimaryRowTempThreshold2, ::ui::theme::kError);
        }
        ok &= tempThresholdOk;
    }
    else
    {
        setRowColor(kPrimaryRowTempThreshold1, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTempThreshold2, ::ui::theme::kNormal);
    }

    if (methane && activate.GetKeyInfo(app::core::access_keys::kTempComp))
    {
        bool okTcT1 = false;
        bool okTcT2 = false;
        bool okTcT3 = false;
        const int tcT1 = parseInt(kPrimaryRowTCompTemp1, 0, 127, &okTcT1);
        const int tcT2 = parseInt(kPrimaryRowTCompTemp2, 0, 127, &okTcT2);
        const int tcT3 = parseInt(kPrimaryRowTCompTemp3, 0, 127, &okTcT3);
        bool okC1 = false;
        bool okC2 = false;
        bool okC3 = false;
        bool okC4 = false;
        const numeric::fixed c1 = parseFixed(kPrimaryRowTCompCoeff1, &okC1);
        const numeric::fixed c2 = parseFixed(kPrimaryRowTCompCoeff2, &okC2);
        const numeric::fixed c3 = parseFixed(kPrimaryRowTCompCoeff3, &okC3);
        const numeric::fixed c4 = parseFixed(kPrimaryRowTCompCoeff4, &okC4);
        const bool tOk = okTcT1 && okTcT2 && okTcT3 && tcT1 < tcT2 && tcT2 < tcT3;
        const bool cOk = okC1 && okC2 && okC3 && okC4 &&
                         c1 > numeric::fixed(0) &&
                         c2 > numeric::fixed(0) &&
                         c3 > numeric::fixed(0) &&
                         c4 > numeric::fixed(0);
        tempCompTableOk = tOk && cOk;
        if (!tOk)
        {
            setRowColor(kPrimaryRowTCompTemp1, ::ui::theme::kError);
            setRowColor(kPrimaryRowTCompTemp2, ::ui::theme::kError);
            setRowColor(kPrimaryRowTCompTemp3, ::ui::theme::kError);
        }
        if (!cOk)
        {
            setRowColor(kPrimaryRowTCompCoeff1, ::ui::theme::kError);
            setRowColor(kPrimaryRowTCompCoeff2, ::ui::theme::kError);
            setRowColor(kPrimaryRowTCompCoeff3, ::ui::theme::kError);
            setRowColor(kPrimaryRowTCompCoeff4, ::ui::theme::kError);
        }
        ok &= tempCompTableOk;
    }
    else
    {
        tempCompTableOk = true;
        setRowColor(kPrimaryRowTCompTemp1, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompTemp2, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompTemp3, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompCoeff1, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompCoeff2, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompCoeff3, ::ui::theme::kNormal);
        setRowColor(kPrimaryRowTCompCoeff4, ::ui::theme::kNormal);
    }

    settingsTableOk = ok;
    return ok;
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
    auto parseInt = [&](int row, bool* outOk = nullptr) -> int {
        bool ok = false;
        const int value = QLocale::c().toInt(textAt(row), &ok);
        ok = ok && value >= 0 && value <= 127;
        setRowColor(row, ok ? ::ui::theme::kNormal : ::ui::theme::kError);
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };
    auto parseFixedPositive = [&](int row, bool* outOk = nullptr) -> numeric::fixed {
        bool ok = true;
        numeric::fixed value = 0;
        try
        {
            value = numeric::fixed(textAt(row).toStdString());
            ok = value > numeric::fixed(0);
        }
        catch(...)
        {
            ok = false;
        }
        setRowColor(row, ok ? ::ui::theme::kNormal : ::ui::theme::kError);
        if (outOk != nullptr)
            *outOk = ok;
        return value;
    };

    bool okT1 = false;
    bool okT2 = false;
    bool okT3 = false;
    const int t1 = parseInt(kPrimaryRowTCompTemp1, &okT1);
    const int t2 = parseInt(kPrimaryRowTCompTemp2, &okT2);
    const int t3 = parseInt(kPrimaryRowTCompTemp3, &okT3);
    bool okC1 = false;
    bool okC2 = false;
    bool okC3 = false;
    bool okC4 = false;
    parseFixedPositive(kPrimaryRowTCompCoeff1, &okC1);
    parseFixedPositive(kPrimaryRowTCompCoeff2, &okC2);
    parseFixedPositive(kPrimaryRowTCompCoeff3, &okC3);
    parseFixedPositive(kPrimaryRowTCompCoeff4, &okC4);

    const bool tempOrderOk = okT1 && okT2 && okT3 && t1 < t2 && t2 < t3;
    const bool coeffOk = okC1 && okC2 && okC3 && okC4;
    if (!tempOrderOk)
    {
        setRowColor(kPrimaryRowTCompTemp1, ::ui::theme::kError);
        setRowColor(kPrimaryRowTCompTemp2, ::ui::theme::kError);
        setRowColor(kPrimaryRowTCompTemp3, ::ui::theme::kError);
    }
    tempCompTableOk = tempOrderOk && coeffOk;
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

void MainWindow::clearRow(QTableWidget* table, int row)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;
    for(int i = 0; i < table->columnCount(); i++)
    {
        auto* item = table->item(row, i);
        if (item != nullptr)
            item->setText("");
    }
}
void MainWindow::setRowColor(QTableWidget* table, int row, QColor color)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;
    for(int i = 0; i < table->columnCount(); i++)
    {
        auto* item = table->item(row, i);
        if (item != nullptr)
            item->setBackground(color);
    }
}
void MainWindow::rowsColorRedraw(QTableWidget* table)
{
    if (table == nullptr)
        return;
    table->blockSignals(true);
    for(int j = 0; j < table->rowCount(); j++)
    {
        auto color = excluded.contains(j) ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
        const bool noReply = (j >= 0 && j < noReplyRows.size()) ? noReplyRows[j] : false;
        if (!excluded.contains(j) && noReply)
            color = ::ui::theme::kNoReply;
        else if (!excluded.contains(j) &&
                 j < static_cast<int>(sgitemArr.size()) &&
                 sgitemArr.at(j)->GetState().Connected &&
                 sgitemArr.at(j)->IsDeprecatedProtocol())
            color = ::ui::theme::kLegacyMark;
        setRowColor(table, j, color);
        auto* headerItem = table->verticalHeaderItem(j);
        if (headerItem != nullptr)
            headerItem->setBackground(QBrush());
    }
    if (workflow.pollIndex >= 0 &&
        workflow.pollIndex < table->rowCount() &&
        !excluded.contains(workflow.pollIndex))
    {
        auto* headerItem = table->verticalHeaderItem(workflow.pollIndex);
        if (headerItem != nullptr)
            headerItem->setBackground(::ui::theme::kRequest);
    }
    table->blockSignals(false);
}
void MainWindow::settingsButton()
{
    SettingsWindow* _settings = new SettingsWindow(mySettings, this);
    _settings->setAttribute(Qt::WA_DeleteOnClose);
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
            ui->actionStart->setToolTip("Остановить");
            for (auto& sgitem : sgitemArr)
            {
                sgitem->OpenProtocol(nullptr, false);
                sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
            }

            workflow.currentMode = app::workflow::Mode::SendRequestData;
            pollingController.Reset();
            ui->actionResetDevices->setVisible(true);
            ui->actionSettings->setEnabled(false);
            ui->actionLicenseKey->setEnabled(false);
            currPort->setText(mySettings->PortName);

            settingsAddressCurrent = 0;
            pollDeviceCountCurrent = 12;
            pollBaseAddressCurrent = 1;
            ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
            ui->tabWidget->setVisible(true);
            if (ui->workToolbarContainer != nullptr)
                ui->workToolbarContainer->setVisible(false);
            if (ui->calibrationToolbarContainer != nullptr)
                ui->calibrationToolbarContainer->setVisible(false);
            refreshAddressControlPanel();
            refreshActionButtonsState();
        }
        else
        {
            ui->actionStart->setChecked(false);
            queryStatus->setText("Ошибка открытия порта");
            QMessageBox::critical(this, nullptr, "Ошибка открытия порта", QMessageBox::Ok);
        }
    }
    else
    {  
        operationQueue.Clear();
        autoReconnectTicksLeft = 0;
        ui->actionStart->setToolTip("Запустить");
        for (auto& sgitem : sgitemArr)
            sgitem->CloseProtocol();

        ui->actionResetDevices->setVisible(false);
        ui->tabWidget->setVisible(false);
        ui->actionSettings->setEnabled(true);
        ui->actionLicenseKey->setEnabled(true);
        currPort->clear();
        statusBarPresenter.ClearAll();
        pollingController.Reset();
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
        queryStatus->setText("Ожидание COM-порта " + mySettings->PortName);
        return;
    }

    for (auto& sgitem : sgitemArr)
    {
        sgitem->OpenProtocol(nullptr, false);
        sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
        sgitem->Disconnect();
    }
    workflow.currentMode = app::workflow::Mode::SendRequestData;
    pollingController.Reset();
    queryStatus->setText("COM-порт восстановлен: " + mySettings->PortName);
}


void MainWindow::timerOverflow1()
{    
    tryAutoReconnectPort();
    const bool portOpen = deviceBackend->IsPortOpen();
    const bool settingsTabActive = ui->tabWidget->currentIndex() == Tabs::settingsTab;
    const int addr = settingsAddressCurrent;
    const int index = kDedicatedDeviceSessionIndex;
    if (index < 0 || index >= static_cast<int>(sgitemArr.size()))
        return;

    app::ui::controllers::PollingEngineController::SettingsContext context{
        portOpen,
        settingsTabActive,
        index,
        addr,
        workflow,
        operationQueue,
        operationQueuePresenter,
        [this](int targetIndex) { return ensureExclusiveWriteWindow(targetIndex); },
        [this]() { releaseExclusiveWriteWindow(); },
        [this](int sessionIndex, int targetAddr) { handleSettingsTabFlow(sessionIndex, targetAddr); },
        [this]() { refreshActionButtonsState(); }
    };
    pollingEngine.TickSettings(context);
}

void MainWindow::handleSettingsTabFlow(int index, int addr)
{
    if (index < 0 || index >= static_cast<int>(sgitemArr.size()))
        return;

    app::ui::presenters::SettingsPresenter::Context context{
        *sgitemArr.at(index),
        workflow,
        newSettings,
        newTCompSettings,
        writeTempCompAfterPrimary,
        index,
        addr,
        [this](bool success) { verifyData(success); },
        [this]() { setResponseOk(); },
        [this]() { setResponseNoReply(); },
        [this]() { setResponseNA(); },
        [](int) {},
        [this](const QString& text) { queryStatus->setText(text); }
    };
    settingsPresenter.Tick(context);
}

void MainWindow::timerOverflow2()
{
    tryAutoReconnectPort();
    const bool portOpen = deviceBackend->IsPortOpen();
    int tabIndex = ui->tabWidget->currentIndex();
    const bool pollingTabActive = tabIndex == Tabs::workModeTab || tabIndex == Tabs::calibrationTab;
    if (!pollingTabActive)
    {
        app::ui::controllers::PollingEngineController::RangeContext inactiveContext{
            portOpen,
            false,
            workflow,
            operationQueue,
            operationQueuePresenter,
            pollingController,
            []() {},
            []() {},
            [this]() { refreshActionButtonsState(); }
        };
        pollingEngine.TickRange(inactiveContext);
        return;
    }

    const int activeDeviceCount = activePollDeviceCountForTab(tabIndex);
    const int activeMaxIndex = activeDeviceCount - 1;
    if (workflow.pollIndex < 0 || workflow.pollIndex > activeMaxIndex)
        workflow.pollIndex = 0;
    int addr = pollBaseAddressCurrent;
    auto* table = tabIndex == Tabs::workModeTab ? ui->workModeTableWidget : ui->calibrationTableWidget;

    app::ui::controllers::PollingEngineController::RangeContext context{
        portOpen,
        true,
        workflow,
        operationQueue,
        operationQueuePresenter,
        pollingController,
        [this, tabIndex, addr, table, activeDeviceCount, activeMaxIndex]() {
            runPollingFlowForActiveTab(tabIndex, addr, table, activeDeviceCount, activeMaxIndex);
        },
        [this, addr]() { handleRangeOperationMode(addr); },
        [this]() { refreshActionButtonsState(); }
    };
    pollingEngine.TickRange(context);
}

void MainWindow::clearSystemInfoTable(QTableWidget* table)
{
    if (table == nullptr)
        return;

    const QColor normalBg = table->palette().base().color();
    for (int i = 0; i < table->rowCount(); i++)
    {
        auto* item = table->item(i, 0);
        if (item == nullptr)
            continue;
        item->setText("");
        item->setBackground(normalBg);
    }
}

void MainWindow::populateSystemInfoTable(QTableWidget* table,
                                         const domain::SgitemData& data,
                                         const device::DeviceCapabilities& caps,
                                         const QString& protocolName)
{
    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    QString str;
    const QColor normalBg = table->palette().base().color();
    const QColor errorBg = ::ui::theme::kError;

    const auto setFixedWithParseState = [&](int row,
                                            numeric::fixed value,
                                            domain::SgitemData::ParseError parseError)
    {
        auto* item = table->item(row, 0);
        if (item == nullptr)
            return;

        const bool hasParseError = data.HasParseError(parseError);
        item->setText(hasParseError ? QStringLiteral("NaN")
                                    : QString::fromStdString(value.toString(4)));
        item->setBackground(hasParseError ? errorBg : normalBg);
    };

    QString versionText;
    if (hasExtendedInfo)
        versionText = QString("%1.%2.%3").arg(data.vMaj).arg(data.vMin).arg(data.vBuild);
    else
        versionText = QString("%1.%2 (limited)").arg(data.vMaj).arg(data.vMin);
    const QString protocolText = QString("Протокол: %1").arg(protocolName);
    table->item(0, 0)->setText(versionText + "\n" + protocolText);
    table->item(0, 0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->resizeSection(0, 44);

    setFixedWithParseState(1, data.PGS0, domain::SgitemData::ParseErrorPGS0);
    setFixedWithParseState(2, data.uPGS0, domain::SgitemData::ParseErrorUPGS0);
    setFixedWithParseState(3, data.PGS1, domain::SgitemData::ParseErrorPGS1);
    setFixedWithParseState(4, data.uPGS1, domain::SgitemData::ParseErrorUPGS1);
    setFixedWithParseState(5, data.PGS2, domain::SgitemData::ParseErrorPGS2);
    setFixedWithParseState(6, data.uPGS2, domain::SgitemData::ParseErrorUPGS2);
    setFixedWithParseState(7, data.A1, domain::SgitemData::ParseErrorA1);
    setFixedWithParseState(8, data.B1, domain::SgitemData::ParseErrorB1);
    setFixedWithParseState(9, data.A2, domain::SgitemData::ParseErrorA2);
    setFixedWithParseState(10, data.B2, domain::SgitemData::ParseErrorB2);

    QString f = "орг.: %1, тип: %2";
    QString inf1, inf2, inf3;

    if (!hasExtendedInfo)
    {
        inf1 = "N/A";
        inf2 = "N/A";
        inf3 = "N/A";
    }
    else
    {
        if(data.ID0.raw() == 0 && data.D0.raw() == 0)
        {
            inf1 = "Нет данных";
        }
        else
        {
            inf1 = f.arg(data.ID0.OrgID)
                    .arg(data.ID0.Type);

            if(data.D0.raw() !=0)
            {
                QDate date(data.D0.Year + 2020, data.D0.Month, data.D0.Day);
                inf1 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }

        if(data.ID1.raw() == 0 && data.D1.raw() == 0)
        {
            inf2 = "Нет данных";
        }
        else
        {
            inf2 = f.arg(data.ID1.OrgID)
                    .arg(data.ID1.Type);

            if(data.D1.raw() !=0)
            {
                QDate date(data.D1.Year + 2020, data.D1.Month, data.D1.Day);
                inf2 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }

        if(data.ID2.raw() == 0 && data.D2.raw() == 0)
        {
            inf3 = "Нет данных";
        }
        else
        {
            inf3 = f.arg(data.ID2.OrgID)
                    .arg(data.ID2.Type);

            if(data.D2.raw() !=0)
            {
                QDate date(data.D2.Year + 2020, data.D2.Month, data.D2.Day);
                inf3 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }
    }

    table->item(11,0)->setText(inf1);
    table->item(12,0)->setText(inf2);
    table->item(13,0)->setText(inf3);

    str = QString::number(data.Livecnt) + " (";
    unsigned int d = data.Livecnt/24;
    unsigned int y = d/365;
    if (d != 0)
    {
        str += QString::number(d);
        if(d % 10 == 1 && d % 100 != 11)
          str += " день ";
        else if (d % 10 >= 2 && d % 10 <= 4 && (d % 100 < 10 || d % 100 >= 20))
          str += " дня";
        else
          str += " дней";
        if(y>0)
        {
            str += "; >" + QString::number(y);
            if(y == 1)
              str += " года";
            else
              str += " лет";
        }
    }
    str += ")";
    table->item(14,0)->setText(str);

    table->item(15,0)->setText(QString::number(data.P1cnt));
    table->item(16,0)->setText(QString::number(data.P2cnt));
    table->item(17,0)->setText(QString::number(data.Prcnt));
    table->item(18,0)->setText(QString::number(data.tP1cnt));
    table->item(19,0)->setText(hasTempThresholds ? QString::number(data.tP2cnt) : "N/A");

    str = QString::number(data.iFlags.raw());

    if(data.iFlags.raw() == 0)
        str.append(" (всё в норме)");
    else
    {
        QStringList list;

        if(data.iFlags.EndOfLife)
            list.append("конец жизни");
        else
        {
            if(data.iFlags.SensorBroken)
                list.append("обрыв сенсора");
            else if(data.iFlags.Overload)
                list.append("перегрузка");
            else if(data.iFlags.Threshold2)
                list.append("2 порог");
            else if(data.iFlags.Threshold1)
                list.append("1 порог");

            if(data.iFlags.EEPROMErr)
                list.append("ошибка EEPROM");


            if(data.iFlags.ValveBroken)
                list.append("обрыв клапана");
            else
            {
                if(data.iFlags.ValveOpen)
                    list.append("клапан открыт");
                if(data.iFlags.ValveClosed)
                    list.append("клапан закрыт");
            }

            if(data.iFlags.TempErr)
                list.append("ошибка температуры");
            else if(data.iFlags.TempThreshold2)
                list.append("2 темп. порог");
            else if(data.iFlags.TempThreshold1)
                list.append("1 темп. порог");
        }
        str.append(" (" + list.join(", ") + ")");
    }

    table->item(20,0)->setText(str);
    table->item(21,0)->setText(QString::number(data.rT));
    table->item(22,0)->setText(QString::number(data.dT));
    table->item(23,0)->setText(hasTempComp ? QString::fromStdString(data.tcC0.toString(4)) : "N/A");
    table->item(24,0)->setText(hasTempComp ? QString::fromStdString(data.tcC1.toString(4)) : "N/A");
    table->item(25,0)->setText(hasTempComp ? QString::fromStdString(data.tcC2.toString(4)) : "N/A");
    table->item(26,0)->setText(hasTempComp ? QString::fromStdString(data.tcC3.toString(4)) : "N/A");
    table->item(27,0)->setText(hasTempComp ? QString::number(data.tcT0) : "N/A");
    table->item(28,0)->setText(hasTempComp ? QString::number(data.tcT1) : "N/A");
    table->item(29,0)->setText(hasTempComp ? QString::number(data.tcT2) : "N/A");

    // Re-apply NaN highlighting for values represented as text.
    for (int row = 0; row < table->rowCount(); ++row)
    {
        auto* item = table->item(row, 0);
        if (item == nullptr)
            continue;
        const QString text = item->text().trimmed();
        const bool isNaN = text.compare("NaN", Qt::CaseInsensitive) == 0;
        item->setBackground(isNaN ? errorBg : normalBg);
    }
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
    delete mySettings;
    mySettings = nullptr;
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (timer1 != nullptr)
        timer1->stop();
    if (timer2 != nullptr)
        timer2->stop();

    operationQueue.Clear();

    const auto trendList = trendWindows.values();
    for (const auto& window : trendList)
    {
        if (window != nullptr)
            window->close();
    }
    trendWindows.clear();

    const auto sysInfoList = systemInfoWindows.values();
    for (const auto& window : sysInfoList)
    {
        if (window != nullptr)
            window->close();
    }
    systemInfoWindows.clear();

    for (auto& sgitem : sgitemArr)
        sgitem->CloseProtocol();
    if (deviceBackend != nullptr && deviceBackend->IsPortOpen())
        deviceBackend->ClosePort();

    QMainWindow::closeEvent(event);
}
} // namespace app::ui







