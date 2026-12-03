#include "app/ui/windows/mainwindow.h"
#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/core/localenumeric.h"
#include "app/core/settings.h"
#include "app/presentation/models/deviceuistate.h"
#include "app/ui/theme.h"
#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/windowchrome.h"
#include "app/ui/trend/trendwindow.h"
#include "app/ui/windows/calibrationtab.h"
#include "app/ui/windows/primarysettingstab.h"
#include "app/ui/windows/workmodetab.h"
#include "app/core/utf8text.h"
#include "ui_mainwindow.h"
#include "build_version.h"
#include <QCloseEvent>
#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTabWidget>
#include <QMoveEvent>
#include <QResizeEvent>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>
#include <utility>
#include <limits>

namespace app::ui{
namespace
{
constexpr int kSignalColumnWork = 8;
constexpr int kCalibrationResourceColumn = 6;
constexpr int kSignalColumnCalibration = 7;
constexpr int kSignalColumnWidthPx = 69;
constexpr int kStatusIoBlinkIntervalMs = 110;
constexpr int kStatusIoActivityWindowMs = 420;
constexpr int kStatusIndicatorLedSizePx = 10;
constexpr int kStatusIndicatorWidthPx = 14;
constexpr int kStatusIndicatorOffGray = 78;
constexpr int kPrimarySpinButtonWidthPx = 24;
constexpr int kMaxWritableSensorResource = 43800;

} // namespace

MainWindow::MainWindow(app::core::Activate& activate, QWidget *parent) :
    QMainWindow(parent),
    ui_(new Ui::MainWindow),
    activate_(activate),
    primarySettingsOrchestrator_(primarySettingsForm_, workflow_, operationQueue_)
{
    ui_->setupUi(this);
    applyUtf8FormTexts();
    qApp->installEventFilter(this);
    calibrationTab_ = std::make_unique<app::ui::tabs::CalibrationTab>(ui_);
    workModeTab_ = std::make_unique<app::ui::tabs::WorkModeTab>(ui_);
    const int initialPollingTab = ui_->tabWidget->currentIndex();
    windowchrome::applyWindowButtons(this, true, true);

    deviceSessionManager_.Initialize(app::orchestration::PollingOrchestrator::kDeviceSessionCount);
    pollingOrchestrator_.Initialize(app::orchestration::PollingOrchestrator::kWorkDeviceCount);

    pollTimer_ = new QTimer(this);

    mainWindowBootstrapFeature_.InitializeTables({
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        ui_->methaneTableWidget,
        ui_->carbonMonoxideTableWidget,
        &pollingOrchestrator_.Signals(),
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        app::orchestration::PollingOrchestrator::kCalibrationDeviceCount,
        kSignalColumnWork,
        kSignalColumnCalibration,
        kSignalColumnWidthPx,
        app::core::utf8::u8s(u8"Связь"),
        QStringList()
            << app::core::utf8::u8s(u8"Тип")
            << QStringLiteral("SN")
            << app::core::utf8::u8s(u8"Напряжение")
            << app::core::utf8::u8s(u8"Концентрация")
            << app::core::utf8::u8s(u8"Темп.")
            << app::core::utf8::u8s(u8"Пороги")
            << app::core::utf8::u8s(u8"Т. пор.")
            << app::core::utf8::u8s(u8"Время"),
        QStringList()
            << app::core::utf8::u8s(u8"Тип")
            << QStringLiteral("SN")
            << app::core::utf8::u8s(u8"Напряжение")
            << app::core::utf8::u8s(u8"Концентрация")
            << app::core::utf8::u8s(u8"Темп.")
            << app::core::utf8::u8s(u8"Пороги")
            << app::core::utf8::u8s(u8"Ресурс")
            << app::core::utf8::u8s(u8"Связь"),
        [this]() { applyTableTypography(); }
    });

    initializeUiConnections();
    connect(ui_->carbonMonoxideTableWidget,
            &QTableWidget::itemChanged,
            this,
            [this](QTableWidgetItem*) { validateCalibrationTables(); });
    connect(ui_->methaneTableWidget,
            &QTableWidget::itemChanged,
            this,
            [this](QTableWidgetItem*) { validateCalibrationTables(); });
    ui_->sensorResourceSpinBox->setMaximum(std::numeric_limits<int>::max());
    ui_->sensorResourceSpinBox->setSuffix(app::core::utf8::u8s(u8" ч"));
    ui_->sensorResourceSpinBox->setMinimumWidth(
        std::max(ui_->sensorResourceSpinBox->minimumWidth(), ui_->sensorResourceSpinBox->minimumSizeHint().width()));
    connect(ui_->sensorResourceSpinBox,
            qOverload<int>(&QSpinBox::valueChanged),
            this,
            [this](int) { refreshSettingsWriteAvailability(); });
    connect(ui_->setGasMix1RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    connect(ui_->setGasMix2RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    connect(ui_->setGasMix3RadioButton, &QRadioButton::clicked, this, [this]() { refreshCalibrationSelection(); });
    bindPollingTableSignals(ui_->workModeTableWidget, &MainWindow::showWorkTableContextMenu);
    bindPollingTableSignals(ui_->calibrationTableWidget, &MainWindow::showCalibrationTableContextMenu);

    const QString hideExcludedHint = app::core::utf8::u8s(
        u8"Двойной клик ЛКМ по заголовку: скрыть/показать неопросные строки. Двойной клик ПКМ: исключить из опроса строки в обрыве.");
    ui_->workModeTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);
    ui_->calibrationTableWidget->horizontalHeader()->setToolTip(hideExcludedHint);

    settingsTabPage_ = ui_->tabWidget->widget(0);
    workModeTabPage_ = ui_->tabWidget->widget(1);
    calibrationTabPage_ = ui_->tabWidget->widget(2);

    activate_.ActivateKeyFile();
    applyRegisteredUiState();

    appSettings_ = std::make_unique<app::core::Settings>();
    bindDeviceOperations(initialPollingTab);

    initializeWindowUi();
    if (appSettings_ != nullptr)
        appSettings_->restoreMainWindowState(*this);

    loadAppSettings();
    applySignalStatsSettings();
    initializeHotkeys();
    ui_->calibrateSelectedButton->setText(app::core::utf8::u8s(u8"Градуировать опрашиваемые ПГС 1"));
    ui_->calibrateSelectedButton->setRichText(
        app::core::utf8::u8s(u8"Градуировать опрашиваемые ").toHtmlEscaped() + QStringLiteral("<b>ПГС 1</b>"));
    ui_->calibrateSelectedButton->setToolTip(app::core::utf8::u8s(u8"Градуировать опрашиваемые ПГС 1"));
    ui_->calibrateSelectedButton->setStyleSheet(QString());
    ui_->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui_->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // By default all active rows are included in polling.
    connect(ui_->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() {
                refreshActionButtonsState();
                pollingNavigation_.Tables().RefreshCalibrationHeader();
            });
    pollingNavigation_.RefreshRangeTables();
    pollingNavigation_.Tables().SyncExcludedRowInteractivity();
    refreshActionButtonsState();
    pollingNavigation_.Tables().RefreshCalibrationHeader();
    connect(&operationOrchestrator_.Feedback(),
            &app::presentation::models::OperationFeedback::resultReported,
            this,
            [this](int, const QString& text, bool success) { showActionResultToast(text, success); });

    primarySettingsTab_.EnsureDefaultSensorSelection();
    isTempCompTableValid_ = primarySettingsForm_.ApplySensorTypeDefaults(*appSettings_);
    refreshSettingsTabState();
    isTempCompTableValid_ = primarySettingsForm_.ValidateTempCompTab();
    pollTimer_->start(app::orchestration::PollingOrchestrator::kPollDriverTickMs);
}

void MainWindow::applyUtf8FormTexts()
{
    ui_->primaryAddressHintLabel->setText(app::core::utf8::u8s(u8"Адрес датчика задается в верхней панели."));
    ui_->readSettingsButton->setText(app::core::utf8::u8s(u8"Прочитать настройки"));
    ui_->writeSettingsButton->setText(app::core::utf8::u8s(u8"Записать настройки"));
    ui_->resetCheckBox->setText(app::core::utf8::u8s(u8"Обнулить прибор"));
    ui_->sensorResourceLabel->setText(app::core::utf8::u8s(u8"Ресурс сенсора:"));
    ui_->defaultSensorResourceButton->setText(app::core::utf8::u8s(u8"По умолчанию"));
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
        ui_->sensorResourceSpinBox,
        ui_->sensorResourceLabel,
        ui_->defaultSensorResourceButton,
        ui_->resetCheckBox,
        []() -> QWidget* { return new QWidget(); },
        [this]() {
            primarySettingsForm_.SyncUnifiedFromLegacy();
        },
          [this]() {
              isTempCompTableValid_ = primarySettingsForm_.ValidateTempCompTab();
          },
          [this]() { refreshSettingsTabState(); }
      });
    syncCalibrationResourceColumnVisibility();
}

void MainWindow::showWorkTableContextMenu(QPoint pos)
{
    if (workModeTab_ == nullptr)
        return;

    QTableWidget* table = workModeTab_->Table();
    const int row = workModeTab_->ResolveContextMenuRow(pos, activePollDeviceCount()).value_or(-1);

    pollingDeviceActions_.ShowWorkContextMenu({
        row,
        pollingNavigation_.Tables().AddressAt(0),
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        table,
        pos,
        this,
        &pollingNavigation_.Tables().ExcludedRows(),
        &deviceSessionManager_,
        [this](int absoluteAddr) { return pollingNavigation_.RowForAddress(absoluteAddr); },
        [this](int operationId, const QString& text, bool success) { emit operationOrchestrator_.Feedback().resultReported(operationId, text, success); },
        [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
        [this](app::workflow::Mode mode, app::workflow::RangeSessionTarget target) { queueRangeWrite(mode, target); },
        [this](uint addr) { showResetDeviceMenu(addr); },
        [this]() { startSensorDiscovery(); }
    });
}

void MainWindow::showCalibrationTableContextMenu(QPoint pos)
{
    if (calibrationTab_ == nullptr)
        return;

    QTableWidget* table = calibrationTab_->Table();
    const int row = calibrationTab_->ResolveContextMenuRow(pos, activePollDeviceCount()).value_or(-1);

    pollingDeviceActions_.ShowCalibrationContextMenu({
        row,
        pollingNavigation_.Tables().AddressAt(0),
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        calibrationOrchestrator_.CurrentGasMix(),
        GasMixTable::GasMix2,
        GasMixTable::GasMix3,
        FLAG_CO_TYPE,
        table,
        pos,
        this,
        &pollingNavigation_.Tables().ExcludedRows(),
        &deviceSessionManager_,
        [this](int absoluteAddr) { return pollingNavigation_.RowForAddress(absoluteAddr); },
        [this](int operationId, const QString& text, bool success) { emit operationOrchestrator_.Feedback().resultReported(operationId, text, success); },
        [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
        [this](app::workflow::Mode mode, app::workflow::RangeSessionTarget target) { queueRangeWrite(mode, target); },
        [this, targetRow = row, targetAddress = pollingNavigation_.Tables().AddressAt(row)]() {
            if (pollingNavigation_.RowForAddress(targetAddress) != targetRow)
                return;
            if (!canCalibratePollingRow(targetRow))
                return;
            queueRangeWrite(app::workflow::Mode::WriteCalib, {{targetRow}, {targetAddress}});
        },
        [this](uint absoluteAddr) { showResetCalibrationMenu(absoluteAddr); },
        [this](uint addr) { showResetDeviceMenu(addr); },
        [this]() { startSensorDiscovery(); }
    });
}

void MainWindow::startSensorDiscovery()
{
    pollingOrchestrator_.StartDiscovery(
        [this](const QVector<int>& addresses) { pollingNavigation_.ApplyDiscoveredAddresses(addresses); });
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
        QString(app::core::utf8::u8s(u8"Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]%5"))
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
    {
        ui_->toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        ui_->toolBar->setWindowTitle(app::core::utf8::u8s(u8"Панель инструментов"));
    }

    if (ui_->actionStart != nullptr)
    {
        ui_->actionStart->setText(app::core::utf8::u8s(u8"Пуск"));
    }
    if (ui_->actionSettings != nullptr)
    {
        ui_->actionSettings->setText(app::core::utf8::u8s(u8"Настройки"));
    }
    if (ui_->actionLicenseKey != nullptr)
    {
        ui_->actionLicenseKey->setText(app::core::utf8::u8s(u8"Активация"));
    }
    if (ui_->actionAbout != nullptr)
    {
        ui_->actionAbout->setText(app::core::utf8::u8s(u8"О программе"));
    }
    if (ui_->actionResetDevices != nullptr)
    {
        ui_->actionResetDevices->setText(app::core::utf8::u8s(u8"Сброс"));
        ui_->actionResetDevices->setToolTip(QString());
        ui_->actionResetDevices->setStatusTip(QString());
        ui_->actionResetDevices->setWhatsThis(QString());
    }
}

void MainWindow::initializeAddressControlPanel()
{
    addressControlPanel_.Setup(ui_->tabWidget,
        {[this](int value) { onSettingsAddressChanged(value); },
         [this](int value) { pollingNavigation_.ChangePollCount(value); },
         [this]() { pollingNavigation_.ShiftBaseAddress(-1); },
         [this]() { pollingNavigation_.ShiftBaseAddress(1); }});
    updateAddressControlPanel();
}

int MainWindow::activePollDeviceCount() const
{
    return pollingNavigation_.Tables().ActiveCount();
}

void MainWindow::markPollingRowStaleForWrite(int row)
{
    if (row < 0 || row >= activePollDeviceCount() || row >= deviceSessionManager_.SessionCount())
        return;

    pollingNavigation_.Tables().MarkRowStale(row);
    pollingNavigation_.Tables().RedrawAllTables();
}

bool MainWindow::isSensorResourceWritable() const
{
    if (ui_ == nullptr || ui_->sensorResourceSpinBox == nullptr)
        return true;

    if (!activate_.IsRegistered() || !activate_.HasAccess(app::core::access_keys::kSensorResource))
        return true;

    const int value = ui_->sensorResourceSpinBox->value();
    return value >= 0 && value <= kMaxWritableSensorResource;
}

void MainWindow::refreshSensorResourceWriteState()
{
    if (ui_ == nullptr || ui_->sensorResourceSpinBox == nullptr)
        return;

    const bool valid = isSensorResourceWritable();
    if (valid)
    {
        ui_->sensorResourceSpinBox->setStyleSheet(QString());
        ui_->sensorResourceSpinBox->setToolTip(QString());
    }
    else
    {
        ui_->sensorResourceSpinBox->setStyleSheet(
            "QSpinBox { background: #FDECEC; color: #B42318; border: 1px solid #F04438; }");
          ui_->sensorResourceSpinBox->setToolTip(
              app::core::utf8::u8s(u8"Значение считано из прибора, но выходит за допустимый диапазон записи."));
    }
}

void MainWindow::syncCalibrationResourceColumnVisibility()
{
    if (ui_ == nullptr || ui_->calibrationTableWidget == nullptr)
        return;

    const bool canShowResource =
        activate_.IsRegistered() &&
        (activate_.HasAccess(app::core::access_keys::kSensorResource) ||
         activate_.HasAccess(app::core::access_keys::kSystemInfo));

    if (ui_->calibrationTableWidget->columnCount() > kCalibrationResourceColumn)
        ui_->calibrationTableWidget->setColumnHidden(kCalibrationResourceColumn, !canShowResource);
}

void MainWindow::updateAddressControlPanel()
{
    addressControlPanel_.Refresh(
        pollingNavigation_.AddressPanelState(ui_->tabWidget->currentIndex(), settingsAddressCurrent_));
}

void MainWindow::setupWorkModeTabLayout()
{
    if (workModeTab_ == nullptr)
        return;

    workModeTab_->SetupLayout([this]() { refreshWorkModeStopwatchColumn(true); });
}

void MainWindow::refreshWorkModeStopwatchColumn(bool force)
{
    auto* table = workModeTab_->Table();
    const int rowCount = std::min({activePollDeviceCount(), deviceSessionManager_.SessionCount(), table->rowCount()});
    QVector<app::ui::tabs::WorkModeTab::StopwatchRow> rows;
    rows.reserve(rowCount);
    QVector<int> degradedRows;
    auto& visuals = pollingOrchestrator_.Visuals();
    for (int row = 0; row < rowCount; ++row)
    {
        const auto snapshot = deviceSessionManager_.SnapshotAt(row);
        const auto visual = visuals.CurrentState(
            row, pollingNavigation_.Tables().ExcludedRows(),
            [&snapshot](int) { return snapshot.state.Connected; },
            [&snapshot](int) { return snapshot.isDeprecatedProtocol; });
        rows.push_back({
            pollingNavigation_.Tables().AddressAt(row), snapshot.threshold2OrOverloadStartedMonotonicMs,
            snapshot.data != nullptr && !visual.noReply, visual.excluded
        });
        if (visual.degradedSignalLevel >= 0)
            degradedRows.push_back(row);
    }

    bool redraw = false;
    for (const int row : workModeTab_->RefreshStopwatch(rows, force))
    {
        if (degradedRows.contains(row))
        {
            visuals.ClearRowDegraded(row);
            redraw = true;
        }
    }
    if (redraw)
        pollingNavigation_.Tables().RedrawRows(*table);
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    primarySettingsTab_.SetupLayout(
        this,
        {
            [this]() { refreshSettingsTabState(); },
            [this]() {
                isTempCompTableValid_ = primarySettingsForm_.ApplySensorTypeDefaults(*appSettings_);
                refreshSettingsTabState();
            },
            [this]() {
                isTempCompTableValid_ = primarySettingsForm_.ValidateTempCompTab();
                refreshSettingsTabState();
            }
        });
    primarySettingsForm_.SyncUnifiedFromLegacy();
}

void MainWindow::setupCalibrationTabLayout()
{
    if (calibrationTab_ == nullptr)
        return;

    calibrationTab_->SetupLayout();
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

bool MainWindow::hasAnyConnectedPolledDevice()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount(); ++row)
    {
        if (pollingNavigation_.Tables().ExcludedRows().contains(row))
            continue;
        if (deviceSessionManager_.StateAt(row).Connected)
            return true;
    }
    return false;
}

bool MainWindow::canCalibratePollingRow(int row)
{
    const int activeCount = activePollDeviceCount();
    if (row < 0 || row >= activeCount || row >= deviceSessionManager_.SessionCount())
        return false;
    if (pollingNavigation_.Tables().ExcludedRows().contains(row))
        return false;
    return calibrationOrchestrator_.CanCalibrateDevice(deviceSessionManager_.SnapshotAt(row));
}

void MainWindow::refreshActionButtonsState()
{
    if (calibrationTab_)
        calibrationTab_->ApplyActionState(calibrationOrchestrator_.GetActionState(calibrationPlan(),
                                                                                hasAnyConnectedPolledDevice()));
}

void MainWindow::applySignalStatsSettings()
{
    const bool enabled = (appSettings_ != nullptr) ? appSettings_->App().signalStatsEnabled : true;
    pollingOrchestrator_.Signals().ApplyEnabled(
        enabled,
        pollingNavigation_.Tables().AddressAt(0),
        activePollDeviceCount(),
        pollingNavigation_.Tables().ExcludedRows());
}

void MainWindow::resetAllDevices()
{
    operationOrchestrator_.BeginBroadcastResetAll();
}

void MainWindow::openTrendWindowForPollingRow(int row, int column)
{
    Q_UNUSED(column)

    if (pollingNavigation_.Tables().ExcludedRows().contains(row))
        return;

    pollingDeviceActions_.Views().OpenTrendWindowForRow({
        row,
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        pollingNavigation_.Tables().AddressAt(0),
        [this](int index) { return deviceSessionManager_.ResultAt(index); }
    });
}

void MainWindow::showResetDeviceMenu(uint addr)
{
    operationOrchestrator_.QueueResetDevice({static_cast<int>(addr)});
}

void MainWindow::showResetCalibrationMenu(uint absoluteAddr)
{
    const auto index = pollingNavigation_.RowForAddress(static_cast<int>(absoluteAddr));
    if (!index || *index >= deviceSessionManager_.SessionCount() || !deviceSessionManager_.ResultAt(*index))
        return;

    const auto text = app::core::utf8::u8s(u8"Вы уверены, что хотите сбросить градуировку прибора № %1?");
    if (QMessageBox::question(this, nullptr, text.arg(absoluteAddr), QMessageBox::Ok, QMessageBox::Cancel)
        == QMessageBox::Ok)
    {
        queueRangeWrite(app::workflow::Mode::ResetCalibration, {{*index}, {static_cast<int>(absoluteAddr)}});
    }
}

void MainWindow::startTemperatureCorrection()
{
    const auto plan =
        calibrationOrchestrator_.BuildTemperatureCorrectionPlan(
            app::orchestration::PollingOrchestrator::kCalibrationDeviceCount,
            pollingNavigation_.Tables().ExcludedRows());
    if (!plan.ShouldStart())
        return;

    operationOrchestrator_.EnqueueProgress(
        operationQueue_,
        app::workflow::Mode::WriteTempData,
        {},
        app::core::utf8::u8s(u8"Корректировка температуры"),
        plan.progressTotal,
        this);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event != nullptr &&
        event->type() == QEvent::KeyPress &&
        isActiveWindow() &&
        ui_ != nullptr &&
        ui_->tabWidget != nullptr &&
        ui_->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if ((keyEvent->modifiers() & Qt::ControlModifier) != 0 &&
            (keyEvent->key() == Qt::Key_Left || keyEvent->key() == Qt::Key_Right))
        {
            addressControlPanel_.StepSettingsAddressByShortcut(keyEvent->key() == Qt::Key_Left ? -1 : 1);
            return true;
        }
    }

    primarySettingsTab_.HandleSpinSyncArming(watched, event, kPrimarySpinButtonWidthPx);

    const int tabIndex = ui_->tabWidget->currentIndex();
    if (pollingNavigation_.HandleBulkExcludeEvent(watched, event, tabIndex))
        return true;

    if (calibrationTab_ && calibrationTab_->HandleHeaderCtrlSelection(watched, event, activePollDeviceCount()))
        return true;

    if (pollingNavigation_.HandleHeaderDragEvent(watched, event, tabIndex))
        return true;

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::tabChanged(int index)
{
    if (index != Tabs::settingsTab && primarySettingsTab_.ReadInProgress())
        primarySettingsOrchestrator_.CancelRead();

    if (index == Tabs::settingsTab)
        primarySettingsTab_.ClearActionFeedback();

    pollingNavigation_.HandleTabChanged(index);

    if (index == Tabs::workModeTab)
        refreshWorkModeStopwatchColumn(true);
}

void MainWindow::onSettingsAddressChanged(int value)
{
    settingsAddressCurrent_ = value;
    if (workflow_.mode() == app::workflow::Mode::WriteSettings)
    {
        updateAddressControlPanel();
        return;
    }
    if (app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex < 0 ||
        app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex >= deviceSessionManager_.SessionCount())
        return;
    deviceSessionManager_.DisconnectAt(app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex);
    updateAddressControlPanel();
}

app::orchestration::CalibrationOrchestrator::CalibrationBatchPlan MainWindow::calibrationPlan()
{
    return calibrationOrchestrator_.BuildCalibrationBatchPlan(
        calibrationTab_ ? calibrationTab_->SelectedRows() : QVector<int>{},
        activePollDeviceCount(),
        app::orchestration::PollingOrchestrator::kCalibrationDeviceCount,
        pollingNavigation_.Tables().ExcludedRows(),
        [this](int row) { return canCalibratePollingRow(row); });
}

void MainWindow::startCalibration()
{
    auto plan = calibrationPlan();
    if (!plan.ShouldStart())
        return;

    for (int& row : plan.targetRows)
        row = pollingNavigation_.Tables().AddressAt(row);
    operationOrchestrator_.QueueCalibrationBatch(operationQueue_, {
        std::move(plan.targetRows),
        calibrationOrchestrator_.CurrentGasMix(),
        static_cast<uint>(activate_.GetOrgID()),
        calibrationOrchestrator_.GasMixValuesForSensor(*appSettings_, FLAG_CH4_TYPE),
        calibrationOrchestrator_.GasMixValuesForSensor(*appSettings_, FLAG_CO_TYPE)
    }, this);
}

void MainWindow::queueRangeWrite(app::workflow::Mode mode, app::workflow::RangeSessionTarget target)
{
    if (pollingNavigation_.RowForAddress(target.address.value) == target.index.value)
        markPollingRowStaleForWrite(target.index.value);
    operationOrchestrator_.EnqueueLoading(operationQueue_, mode, target, this);
}

void MainWindow::startPrimarySettingsWrite()
{
    if (!primarySettingsTab_.IsCurrent())
        return;

    const int uiOperationId = operationOrchestrator_.AllocateOperationId();
    operationOrchestrator_.ShowLoading(uiOperationId, this);
    primarySettingsTab_.SetActionFeedback(
        app::core::utf8::u8s(u8"Подготовка записи настроек..."),
        app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
    const auto validation = primarySettingsOrchestrator_.StartWrite({
        .targetAddress = settingsAddressCurrent_,
        .operationId = uiOperationId,
        .resetRequested = ui_->resetCheckBox->isChecked(),
        .sensorResourceValue = ui_->sensorResourceSpinBox->value()
    });
    isTempCompTableValid_ = validation.tempCompTableOk;
}

void MainWindow::showTempCompChartForRow(int row)
{
    if (row < 0 ||
        row >= app::orchestration::PollingOrchestrator::kWorkDeviceCount ||
        row >= deviceSessionManager_.SessionCount())
        return;

    const int absoluteAddr = pollingNavigation_.Tables().AddressAt(row);
    const auto state = deviceSessionManager_.StateAt(row);
    auto data = deviceSessionManager_.ResultAt(row);
    app::ui::services::TempCompChartService::Context context;
    context.parent = this;
    context.absoluteAddr = absoluteAddr;
    context.portOpen = deviceSessionManager_.IsPortOpen();
    context.connected = state.Connected;
    context.data = data.get();
    context.capabilities = deviceSessionManager_.CapabilitiesAt(row);
    context.createIfMissing = true;
    pollingDeviceActions_.Views().ShowTempCompChart(context);
}

void MainWindow::startPrimarySettingsRead()
{
    primarySettingsOrchestrator_.StartRead(settingsAddressCurrent_);
}

void MainWindow::initializeHotkeys()
{
    nextTabShortcut_ = new QShortcut(this);
    nextTabShortcut_->setKey(Qt::CTRL | Qt::Key_Tab);
    connect(nextTabShortcut_, &QShortcut::activated, this, &MainWindow::switchToNextTab);
}

void MainWindow::initializeUiConnections()
{
    connect(pollTimer_, &QTimer::timeout, this, &MainWindow::timerOverflow);
    connect(ui_->actionAbout, &QAction::triggered, this, &MainWindow::openAboutWindow);
    connect(ui_->actionResetDevices, &QAction::triggered, this, &MainWindow::resetAllDevices);
    connect(ui_->actionSettings, &QAction::triggered, this, &MainWindow::openSettingsWindow);
    connect(ui_->actionStart, &QAction::triggered, this, &MainWindow::togglePortConnection);
    connect(ui_->actionLicenseKey, &QAction::triggered, this, &MainWindow::openActivationWindow);
    connect(ui_->defaultSensorResourceButton, &QPushButton::clicked, this, &MainWindow::applyDefaultSensorResource);
    connect(ui_->readSettingsButton, &QPushButton::clicked, this, &MainWindow::startPrimarySettingsRead);
    connect(ui_->writeSettingsButton, &QPushButton::clicked, this, &MainWindow::startPrimarySettingsWrite);
    connect(ui_->tabWidget, &QTabWidget::currentChanged, this, &MainWindow::tabChanged);
    connect(ui_->tempCorrButton, &QPushButton::clicked, this, &MainWindow::startTemperatureCorrection);
    connect(ui_->calibrateSelectedButton, &QPushButton::clicked, this, &MainWindow::startCalibration);
}

void MainWindow::bindPollingTableSignals(QTableWidget* table, void (MainWindow::*contextMenuSlot)(QPoint))
{
    if (table == nullptr)
        return;

    const QString pollHeaderHint =
        app::core::utf8::u8s(u8"Клик: включить/исключить строку из опроса. Протяжка ЛКМ: исключить диапазон. Протяжка ПКМ: включить диапазон.");

    table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table, &QTableWidget::customContextMenuRequested, this, contextMenuSlot);
    table->verticalHeader()->viewport()->installEventFilter(this);
    table->horizontalHeader()->viewport()->installEventFilter(this);
    table->verticalHeader()->setToolTip(pollHeaderHint);
    connect(table, &QTableWidget::cellDoubleClicked, this, &MainWindow::openTrendWindowForPollingRow);
    connect(table->horizontalHeader(),
            &QHeaderView::sectionDoubleClicked,
            this,
            [this, table](int section) {
                if (table == ui_->workModeTableWidget && section == app::ui::tabs::WorkModeTab::kTriggerTimeColumn)
                    return;
                pollingNavigation_.ToggleHideExcludedRows();
            });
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
    if (appSettings_ == nullptr)
        appSettings_ = std::make_unique<app::core::Settings>();

    if (calibrationTab_)
        calibrationTab_->SetGasMixTableValues(appSettings_->Gas());
    validateCalibrationTables();
}

void MainWindow::validateCalibrationTables()
{
    if (!appSettings_ || !calibrationTab_)
        return;
    calibrationTab_->ShowGasMixValidation(calibrationOrchestrator_.UpdateGasMixes(*appSettings_,
                                                                                 calibrationTab_->ReadGasMixes()));
    refreshCalibrationSelection();
}

void MainWindow::refreshCalibrationSelection()
{
    if (calibrationTab_)
        calibrationOrchestrator_.SelectGasMix(calibrationTab_->SelectedGasMix());
    refreshActionButtonsState();
    pollingNavigation_.Tables().RefreshCalibrationHeader();
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    const bool showTooltip =
        !workflow_.state.suppressActionResultTooltip &&
        workflow_.mode() != app::workflow::Mode::ResetDevice;
    pollingOrchestrator_.Status().ShowActionResultToast(this, statusBarCoordinator_, text, success, showTooltip);

    if (ui_->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        primarySettingsTab_.SetActionFeedback(
            text,
            success ? app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success
                    : app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
    }
}

void MainWindow::applyDefaultSensorResource()
{
    ui_->sensorResourceSpinBox->setValue(::ui::theme::kDefaultLife);
}

void MainWindow::refreshSettingsTabState()
{
    refreshSettingsWriteAvailability();
}

void MainWindow::refreshSettingsWriteAvailability()
{
    const auto state = primarySettingsForm_.ValidateSettingsTab();
    isTempCompTableValid_ = state.tempCompTableOk;
    refreshSensorResourceWriteState();
    ui_->writeSettingsButton->setEnabled(state.settingsTableOk && isSensorResourceWritable());
}

void MainWindow::openSettingsWindow()
{
    activationUiFeature_.ShowSettingsWindow(appSettings_.get(), this, [this]() { applySignalStatsSettings(); });
}

void MainWindow::togglePortConnection()
{
    portLifecycleFeature_.HandleStartStop(ui_->actionStart->isChecked());
    workModeTab_->ClearStopwatch();
}

void MainWindow::bindDeviceOperations(int initialPollingTab)
{
    constexpr int settingsSession = app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex;
    primarySettingsOrchestrator_.BindExchange(
        deviceSessionManager_.SessionAt(settingsSession), pollingOrchestrator_.Status(), statusBarCoordinator_,
        {
            [this]() {
                return operationOrchestrator_.EnsureExclusiveWriteWindow(workflow_, deviceSessionManager_, settingsSession);
            },
            [this]() { operationOrchestrator_.ReleaseExclusiveWriteWindow(workflow_); }
        });
    primarySettingsOrchestrator_.SetCompletionHandlers(
        [this](const auto& completion) {
            emit operationOrchestrator_.Feedback().verificationFinished(
                completion.operationId, completion.result == domain::DeviceOpResult::Success);
        },
        [this]() { refreshSettingsWriteAvailability(); });

    pollingNavigation_.Bind(
        {*pollTimer_, pollDriverFeature_, workflow_, deviceSessionManager_, pollingOrchestrator_.Cadence(),
         statusBarCoordinator_},
        *ui_->workModeTableWidget, *ui_->calibrationTableWidget,
        {.refreshActionButtons = [this]() { refreshActionButtonsState(); },
         .refreshCalibrationSelection = [this]() { refreshCalibrationSelection(); },
         .refreshStopwatch = [this]() { refreshWorkModeStopwatchColumn(true); },
         .refreshAddressControlPanel = [this]() { updateAddressControlPanel(); },
         .syncSystemInfoPermissions = [this]() {
             pollingDeviceActions_.Views().SyncSystemInfoPermissions({
                 activate_.HasAccess(app::core::access_keys::kCalibration),
                 activate_.HasAccess(app::core::access_keys::kSensorResource),
                 activate_.HasAccess(app::core::access_keys::kSensorResource),
                 [this](int address) { return pollingNavigation_.RowForAddress(address).has_value(); }
             });
         },
         .revisitCurrentTab = [this]() { tabChanged(ui_->tabWidget->currentIndex()); },
         .cancelPollForRow = [this](int row) { pollingOrchestrator_.CancelPollForRow(row); },
         .restartPolling = [this]() { operationOrchestrator_.ResumePollingAfterNavigation(workflow_); }},
        initialPollingTab);

    operationOrchestrator_.BindResetCommands({
        workflow_, operationQueue_, pollingOrchestrator_.Cadence(), deviceSessionManager_, pollDriverFeature_,
        statusBarCoordinator_, *pollTimer_, *this, app::orchestration::PollingOrchestrator::kPollDriverTickMs,
        app::orchestration::PollingOrchestrator::kBroadcastResetPollHoldMs,
        [this]() { primarySettingsOrchestrator_.CancelWrite(); },
        [this](app::workflow::DeviceAddress address) { pollingNavigation_.RefreshAfterAddressedReset(address.value); },
        [this]() { pollingNavigation_.RefreshAfterBroadcastReset(); }
    });

    pollingOrchestrator_.BindTick(
        {*pollTimer_, pollDriverFeature_, workflow_, deviceSessionManager_, operationQueue_,
         statusBarCoordinator_, operationOrchestrator_, [this]() { portLifecycleFeature_.TryAutoReconnect(); }},
        {*this, pollingNavigation_.Tables(), [this]() { refreshActionButtonsState(); },
         [this]() { refreshCalibrationSelection(); }},
        {
            [this]() { return primarySettingsOrchestrator_.ReadInProgress(); },
            [this]() { return primarySettingsOrchestrator_.IsWriteStarted(); },
            [this](int address) { primarySettingsOrchestrator_.TickExchange(address); },
            [this]() { primarySettingsOrchestrator_.CancelWrite(); }
        },
        {calibrationOrchestrator_, *appSettings_});
    using app::presentation::presenters::PortControlsPresenter;
    portControls_.emplace(
        PortControlsPresenter::Controls{*ui_->actionStart, *ui_->actionResetDevices, *ui_->actionSettings,
            *ui_->actionLicenseKey, *ui_->tabWidget, *ui_->workToolbarContainer, Tabs::settingsTab},
        statusBarCoordinator_,
        PortControlsPresenter::Hooks{[this]() { pollingNavigation_.RefreshSignalCells(); },
            [this]() { updateAddressControlPanel(); }, [this]() { refreshActionButtonsState(); }});
    portLifecycleFeature_.Bind(
        {deviceSessionManager_, pollingOrchestrator_, workflow_, pollDriverFeature_,
         operationOrchestrator_, *appSettings_},
        {[this](bool clearPending) {
             if (primarySettingsOrchestrator_.ReadInProgress())
                 primarySettingsOrchestrator_.CancelRead();
             primarySettingsOrchestrator_.CancelWrite();
             operationOrchestrator_.CancelForPortChange(workflow_, operationQueue_, clearPending);
         },
         [this]() { applySignalStatsSettings(); },
         [this](app::features::PortEvent event, const QString& portName) { portControls_->Apply(event, portName); }});
}

void MainWindow::timerOverflow()
{
    pollingOrchestrator_.TickUi({
        .tabIndex = ui_->tabWidget->currentIndex(),
        .settingsAddress = settingsAddressCurrent_,
        .legacyFallbackEnabled = appSettings_->App().legacyProtocolEnabled,
        .hasTempCompAccess = activate_.HasAccess(app::core::access_keys::kTempComp),
        .tempCompTableValid = isTempCompTableValid_,
        .orgId = static_cast<uint>(activate_.GetOrgID()),
        .temperatureCorrection = ui_->TempSpinBox->value()
    });
    refreshWorkModeStopwatchColumn();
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
    context.closeDeviceWindows = [this]() { pollingDeviceActions_.Views().CloseAllWindows(); };
    context.deviceSessionManager = &deviceSessionManager_;
    return context;
}

bool MainWindow::shouldConfirmCloseWhilePolling() const
{
    return deviceSessionManager_.IsPortOpen() &&
           pollTimer_ != nullptr &&
           pollTimer_->isActive() &&
           ui_ != nullptr &&
           ui_->actionStart != nullptr &&
           ui_->actionStart->isChecked();
}

MainWindow::~MainWindow()
{
    qApp->removeEventFilter(this);
    delete ui_;
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
    return verticalMaximize_.HandleNativeEvent(*this, message, result) ||
           QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::moveEvent(QMoveEvent* event)
{
    QMainWindow::moveEvent(event);
    verticalMaximize_.TrackGeometry(*this);
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    verticalMaximize_.TrackGeometry(*this);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (shouldConfirmCloseWhilePolling())
    {
        const auto result = QMessageBox::question(
            this,
            app::core::utf8::u8s(u8"Закрытие приложения"),
            app::core::utf8::u8s(u8"Сейчас выполняется опрос датчиков. Закрыть приложение?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (result != QMessageBox::Yes)
        {
            event->ignore();
            return;
        }
    }

    if (appSettings_ != nullptr)
        appSettings_->saveMainWindowState(*this);

    appShutdownFeature_.Shutdown(makeAppShutdownContext());

    QMainWindow::closeEvent(event);
}
} // namespace app::ui



