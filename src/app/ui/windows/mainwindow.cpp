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
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QTabWidget>
#include <QMoveEvent>
#include <QResizeEvent>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <algorithm>
#include <limits>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace app::ui{
namespace
{
constexpr int kWorkTriggerTimeColumn = 7;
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

bool shouldKeepPollingRowStaleAfterOperation(app::workflow::Mode mode)
{
    switch (mode)
    {
    case app::workflow::Mode::WriteSettings:
    case app::workflow::Mode::WriteSettings2:
    case app::workflow::Mode::WriteCalib:
    case app::workflow::Mode::WriteData:
    case app::workflow::Mode::WriteTempData:
    case app::workflow::Mode::ResetDevice:
    case app::workflow::Mode::ResetCalibration:
    case app::workflow::Mode::ResetCounters:
    case app::workflow::Mode::ResetTempData:
    case app::workflow::Mode::WaitWriteOk:
    case app::workflow::Mode::WaitResponse:
        return true;
    default:
        return false;
    }
}

#ifdef Q_OS_WIN
QRect nativeWindowRect(HWND hwnd)
{
    RECT rect{};
    if (hwnd == nullptr || !::GetWindowRect(hwnd, &rect))
        return {};
    return QRect(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

QRect nativeWorkAreaForWindow(HWND hwnd)
{
    if (hwnd == nullptr)
        return {};

    const HMONITOR monitor = ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor == nullptr)
        return {};

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!::GetMonitorInfoW(monitor, &info))
        return {};

    return QRect(info.rcWork.left,
                 info.rcWork.top,
                 info.rcWork.right - info.rcWork.left,
                 info.rcWork.bottom - info.rcWork.top);
}

void setNativeFrameRect(HWND hwnd, const QRect& rect)
{
    if (hwnd == nullptr || !rect.isValid() || rect.isEmpty())
        return;

    ::SetWindowPos(hwnd,
                   nullptr,
                   rect.left(),
                   rect.top(),
                   rect.width(),
                   rect.height(),
                   SWP_NOZORDER | SWP_NOACTIVATE);
}
#endif

QRect clampFrameToAvailable(const QRect& rect, const QRect& available)
{
    if (!rect.isValid() || rect.isEmpty() || !available.isValid() || available.isEmpty())
        return rect;

    const int width = std::min(rect.width(), available.width());
    const int height = std::min(rect.height(), available.height());
    const int maxLeft = available.left() + std::max(0, available.width() - width);
    const int maxTop = available.top() + std::max(0, available.height() - height);
    const int left = std::clamp(rect.left(), available.left(), maxLeft);
    const int top = std::clamp(rect.top(), available.top(), maxTop);
    return QRect(left, top, width, height);
}
} // namespace

MainWindow::MainWindow(app::core::Activate& activate, QWidget *parent) :
    QMainWindow(parent),
    ui_(new Ui::MainWindow),
    activate_(activate)
{
    ui_->setupUi(this);
    applyUtf8FormTexts();
    qApp->installEventFilter(this);
    primarySettingsTab_ = std::make_unique<app::ui::tabs::PrimarySettingsTab>(ui_);
    calibrationTab_ = std::make_unique<app::ui::tabs::CalibrationTab>(ui_);
    workModeTab_ = std::make_unique<app::ui::tabs::WorkModeTab>(ui_);
    lastTabIndex_ = ui_->tabWidget->currentIndex();
    windowchrome::applyWindowButtons(this, true, true);

    deviceSessionManager_.Initialize(app::orchestration::PollingOrchestrator::kDeviceSessionCount);
    pollingOrchestrator_.Initialize(app::orchestration::PollingOrchestrator::kWorkDeviceCount);

    pollTimer_ = new QTimer(this);
    pollTimer_->start(app::orchestration::PollingOrchestrator::kPollDriverTickMs);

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
            [this](QTableWidgetItem*) {
                calibrationOrchestrator_.VerifyTables(*appSettings_, ui_->methaneTableWidget, ui_->carbonMonoxideTableWidget);
                refreshCalibrationSelection();
            });
    connect(ui_->methaneTableWidget,
            &QTableWidget::itemChanged,
            this,
            [this](QTableWidgetItem*) {
                calibrationOrchestrator_.VerifyTables(*appSettings_, ui_->methaneTableWidget, ui_->carbonMonoxideTableWidget);
                refreshCalibrationSelection();
            });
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
    ui_->calibrateSelectedButton->setProperty("gas_enabled", false);
    ui_->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui_->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // By default all active rows are included in polling.
    connect(ui_->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() {
                refreshActionButtonsState();
                applyCalibrationSelectionHeaderHighlight();
            });
    applyPolledDeviceCountToTables();
    syncExcludedRowInteractivity();
    refreshActionButtonsState();
    applyCalibrationSelectionHeaderHighlight();
    connect(this,
            &MainWindow::dataSent,
            this,
            [this](int, const QString& text, bool success) { showActionResultToast(text, success); });

    if (primarySettingsTab_ != nullptr)
        primarySettingsTab_->EnsureDefaultSensorSelection();
    if (appSettings_ != nullptr)
    {
        primarySettingsOrchestrator_.ApplySensorTypeDefaults(
            activate_,
            *appSettings_,
            primarySettingsTab_.get(),
            &isTempCompTableValid_,
            [this]() { refreshSettingsTabState(); });
    }
    isTempCompTableValid_ = primarySettingsOrchestrator_.ValidateTempCompTab(primarySettingsTab_.get());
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
            if (primarySettingsTab_ != nullptr)
                primarySettingsOrchestrator_.SyncUnifiedFromLegacy(activate_, primarySettingsTab_.get());
        },
          [this]() {
              isTempCompTableValid_ = primarySettingsOrchestrator_.ValidateTempCompTab(primarySettingsTab_.get());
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
    const auto row = workModeTab_->ResolveContextMenuRow(pos, deviceSessionManager_.SessionCount());
    if (!row.has_value())
        return;

    pollingOrchestrator_.ShowWorkContextMenu({
        *row,
        pollBaseAddressCurrent_,
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        table,
        pos,
        this,
        &excludedRows_,
        &deviceSessionManager_,
        [this](int absoluteAddr) { return activePollingRowForAbsoluteAddr(absoluteAddr); },
        [this](int operationId, const QString& text, bool success) { emit dataSent(operationId, text, success); },
        [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
        [this](app::workflow::Mode mode, uint32_t index) {
            markPollingRowStaleForWrite(static_cast<int>(index));
            operationOrchestrator_.EnqueueLoading(operationQueue_, mode, index, this);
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

    pollingOrchestrator_.ShowCalibrationContextMenu({
        *row,
        pollBaseAddressCurrent_,
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        calibrationOrchestrator_.CurrentGasMix(),
        GasMixTable::GasMix2,
        GasMixTable::GasMix3,
        FLAG_CO_TYPE,
        table,
        pos,
        this,
        &excludedRows_,
        &deviceSessionManager_,
        [this](int absoluteAddr) { return activePollingRowForAbsoluteAddr(absoluteAddr); },
        [this](int operationId, const QString& text, bool success) { emit dataSent(operationId, text, success); },
        [this](const QString& accessKey) { return activate_.HasAccess(accessKey); },
        [this](app::workflow::Mode mode, uint32_t index) {
            markPollingRowStaleForWrite(static_cast<int>(index));
            operationOrchestrator_.EnqueueLoading(operationQueue_, mode, index, this);
        },
        [this, targetRow = *row]() {
            if (targetRow < 0 || targetRow >= activePollDeviceCount() || targetRow >= deviceSessionManager_.SessionCount())
                return;
            if (!canCalibratePollingRow(targetRow))
                return;
            markPollingRowStaleForWrite(targetRow);
            workflow_.resetWriteCalibState();
            operationOrchestrator_.EnqueueLoading(
                operationQueue_,
                app::workflow::Mode::WriteCalib,
                static_cast<uint32_t>(targetRow),
                this);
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
                              {
                                  [this](int value) {
                                      settingsAddressCurrent_ = value;
                                      onSettingsAddressChanged(value);
                                  },
                                  [this](int value) {
                                      pollingOrchestrator_.HandleUiPollCountChanged({
                                          value,
                                          &pollDeviceCountCurrent_,
                                          &pollBaseAddressCurrent_,
                                          &deviceSessionManager_,
                                          [this]() { applyPolledDeviceCountToTables(); },
                                          [this]() {
                                              pollingOrchestrator_.SyncSystemInfoPermissions({
                                                  activate_.HasAccess(app::core::access_keys::kCalibration),
                                                  activate_.HasAccess(app::core::access_keys::kSensorResource),
                                                  activate_.HasAccess(app::core::access_keys::kSensorResource),
                                                  [this](int absoluteAddr) {
                                                      return isAbsoluteAddrInActivePollRange(absoluteAddr);
                                                  }
                                              });
                                          },
                                          [this]() { updateAddressControlPanel(); }
                                      });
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
    return app::orchestration::PollingOrchestrator::ActivePollDeviceCount(pollDeviceCountCurrent_);
}

void MainWindow::cachePollingRowState(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)
{
    pollingOrchestrator_.CacheRowState({
        absoluteAddr,
        row,
        activePollDeviceCount(),
        noReply,
        deprecatedProtocol,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget
    });
}

void MainWindow::markPollingRowStaleForWrite(int row)
{
    if (row < 0 || row >= activePollDeviceCount() || row >= deviceSessionManager_.SessionCount())
        return;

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

bool MainWindow::handleCalibrationHeaderCtrlSelection(QObject* watched, QEvent* event)
{
    if (ui_ == nullptr || ui_->calibrationTableWidget == nullptr || event == nullptr)
        return false;

    auto* header = ui_->calibrationTableWidget->verticalHeader();
    if (header == nullptr || watched != header->viewport())
        return false;

    auto* table = ui_->calibrationTableWidget;
    auto* selectionModel = table->selectionModel();
    if (selectionModel == nullptr || table->model() == nullptr)
        return false;

    auto rowAtOrNearest = [this, header](const QPoint& pos) {
        if (header == nullptr || header->viewport() == nullptr)
            return -1;

        const int width = std::max(1, header->viewport()->width());
        const int height = std::max(1, header->viewport()->height());
        const QPoint probe(width / 2, std::clamp(pos.y(), 0, height - 1));
        const int row = header->logicalIndexAt(probe);
        return (row >= 0 && row < activePollDeviceCount()) ? row : -1;
    };

    auto applyRange = [this, table, selectionModel](int currentRow) {
        const int previousStart = std::min(calibrationHeaderCtrlStartRow_, calibrationHeaderCtrlEndRow_);
        const int previousEnd = std::max(calibrationHeaderCtrlStartRow_, calibrationHeaderCtrlEndRow_);
        const int currentStart = std::min(calibrationHeaderCtrlStartRow_, currentRow);
        const int currentEnd = std::max(calibrationHeaderCtrlStartRow_, currentRow);
        const int unionStart = std::min(previousStart, currentStart);
        const int unionEnd = std::max(previousEnd, currentEnd);

        for (int targetRow = unionStart; targetRow <= unionEnd; ++targetRow)
        {
            if (!calibrationHeaderCtrlOriginalSelection_.contains(targetRow))
                calibrationHeaderCtrlOriginalSelection_.emplace(
                    targetRow,
                    selectionModel->isRowSelected(targetRow, QModelIndex()));

            const bool inCurrentRange = (targetRow >= currentStart && targetRow <= currentEnd);
            const bool shouldSelect = inCurrentRange
                ? calibrationHeaderCtrlSelectRange_
                : calibrationHeaderCtrlOriginalSelection_.at(targetRow);

            const QModelIndex targetIndex = table->model()->index(targetRow, 0);
            if (!targetIndex.isValid())
                continue;

            selectionModel->select(
                targetIndex,
                (shouldSelect ? QItemSelectionModel::Select : QItemSelectionModel::Deselect) |
                    QItemSelectionModel::Rows);
        }

        calibrationHeaderCtrlEndRow_ = currentRow;
        calibrationHeaderCtrlAppliedRange_ = calibrationHeaderCtrlAppliedRange_ ||
                                            (currentRow != calibrationHeaderCtrlStartRow_);
        refreshActionButtonsState();
        applyCalibrationSelectionHeaderHighlight();
    };

    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !(mouseEvent->modifiers() & Qt::ControlModifier))
            return false;

        const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
        if (row < 0 || row >= activePollDeviceCount())
            return false;

        calibrationHeaderCtrlSelectionActive_ = true;
        calibrationHeaderCtrlStartRow_ = row;
        calibrationHeaderCtrlEndRow_ = row;
        calibrationHeaderCtrlAppliedRange_ = false;
        calibrationHeaderCtrlOriginalSelection_.clear();
        const bool originallySelected = selectionModel->isRowSelected(row, QModelIndex());
        calibrationHeaderCtrlOriginalSelection_.emplace(row, originallySelected);
        calibrationHeaderCtrlSelectRange_ = !originallySelected;
        if (header->viewport() != nullptr)
            header->viewport()->grabMouse();

        if (calibrationHeaderCtrlSelectRange_)
        {
            const QModelIndex rowIndex = table->model()->index(row, 0);
            if (rowIndex.isValid())
            {
                selectionModel->select(rowIndex, QItemSelectionModel::Select | QItemSelectionModel::Rows);
                refreshActionButtonsState();
                applyCalibrationSelectionHeaderHighlight();
            }
        }
        return true;
    }

    if (event->type() == QEvent::MouseMove)
    {
        if (!calibrationHeaderCtrlSelectionActive_)
            return false;

        auto* moveEvent = static_cast<QMouseEvent*>(event);
        if (!(moveEvent->buttons() & Qt::LeftButton))
            return true;

        const int row = rowAtOrNearest(moveEvent->position().toPoint());
        if (row >= 0 && row < activePollDeviceCount())
            applyRange(row);
        return true;
    }

    if (event->type() == QEvent::MouseButtonRelease)
    {
        if (!calibrationHeaderCtrlSelectionActive_)
            return false;

        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const int row = rowAtOrNearest(mouseEvent->position().toPoint());
        if (row >= 0 && row < activePollDeviceCount())
            applyRange(row);

        if (!calibrationHeaderCtrlAppliedRange_)
        {
            const QModelIndex rowIndex = table->model()->index(calibrationHeaderCtrlStartRow_, 0);
            if (rowIndex.isValid())
            {
                selectionModel->select(
                    rowIndex,
                    (calibrationHeaderCtrlSelectRange_ ? QItemSelectionModel::Select
                                                      : QItemSelectionModel::Deselect) |
                        QItemSelectionModel::Rows);
            }
        }

        refreshActionButtonsState();
        applyCalibrationSelectionHeaderHighlight();

        calibrationHeaderCtrlSelectionActive_ = false;
        calibrationHeaderCtrlStartRow_ = -1;
        calibrationHeaderCtrlEndRow_ = -1;
        calibrationHeaderCtrlAppliedRange_ = false;
        calibrationHeaderCtrlSelectRange_ = true;
        calibrationHeaderCtrlOriginalSelection_.clear();
        if (header->viewport() != nullptr && header->viewport()->mouseGrabber() == header->viewport())
            header->viewport()->releaseMouse();
        return true;
    }

    return false;
}

void MainWindow::restorePollingRowsForCurrentRange()
{
    pollingOrchestrator_.RestoreRowsForCurrentRange({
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
    pollingOrchestrator_.ApplyRowVisibility({
        activePollDeviceCount(),
        &excludedRows_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Visuals()
    });
}

void MainWindow::toggleHideExcludedRowsInTables()
{
    const bool hidden = pollingOrchestrator_.ToggleHideExcludedRows({
        activePollDeviceCount(),
        &excludedRows_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &pollingOrchestrator_.Visuals()
    });

    statusBarCoordinator_.SetQuery(
        hidden
            ? app::core::utf8::u8s(u8"Неопросные строки скрыты")
            : app::core::utf8::u8s(u8"Неопросные строки показаны"));
}

void MainWindow::applyPolledDeviceCountToTables()
{
    const int count = activePollDeviceCount();
    pollDeviceCountCurrent_ = count;

    rebuildVisibleExcludedRows();

    const auto setTableUpdatesEnabled = [](QTableWidget* table, bool enabled) {
        if (table == nullptr)
            return;
        table->setUpdatesEnabled(enabled);
        if (table->viewport() != nullptr)
            table->viewport()->setUpdatesEnabled(enabled);
    };

    setTableUpdatesEnabled(ui_->workModeTableWidget, false);
    setTableUpdatesEnabled(ui_->calibrationTableWidget, false);

    for (int row = 0; row < app::orchestration::PollingOrchestrator::kWorkDeviceCount; ++row)
    {
        if (row >= count)
            pollingOrchestrator_.Visuals().SetNoReply(row, false);
    }

    applyPollingRowVisibility();
    restorePollingRowsForCurrentRange();
    refreshSignalCellsForCurrentRange();
    syncExcludedRowInteractivity();

    setTableUpdatesEnabled(ui_->workModeTableWidget, true);
    setTableUpdatesEnabled(ui_->calibrationTableWidget, true);
    if (ui_->workModeTableWidget != nullptr)
        ui_->workModeTableWidget->viewport()->update();
    if (ui_->calibrationTableWidget != nullptr)
        ui_->calibrationTableWidget->viewport()->update();
    refreshWorkModeStopwatchColumn(true);
}

void MainWindow::updateAddressControlPanel()
{
    pollingOrchestrator_.RefreshUiAddressPanel({
        ui_->tabWidget->currentIndex(),
        settingsAddressCurrent_,
        pollDeviceCountCurrent_,
        pollBaseAddressCurrent_,
        [this](int currentTabIndex,
               int settingsAddress,
               int activeCount,
               int maxCount,
               int pollBase,
               int pollEnd,
               bool canShiftLeft,
               bool canShiftRight) {
            pollBaseAddressCurrent_ = pollBase;
            addressControlPanel_.Refresh({
                currentTabIndex,
                Tabs::settingsTab,
                Tabs::workModeTab,
                Tabs::calibrationTab,
                settingsAddress,
                activeCount,
                maxCount,
                pollBase,
                pollEnd,
                canShiftLeft,
                canShiftRight
            });
        }
    });
}

void MainWindow::setupWorkModeTabLayout()
{
    if (workModeTab_ == nullptr)
        return;

    workModeTab_->SetupLayout();
    setupWorkModeStopwatchHeaderIndicator();
}

void MainWindow::setupWorkModeStopwatchHeaderIndicator()
{
    if (workModeStopwatchHeaderIndicator_ != nullptr)
        return;

    auto* header = workModeTableHeader();
    if (header == nullptr || header->viewport() == nullptr)
        return;

    workModeStopwatchHeaderIndicator_ = new QToolButton(header->viewport());
    workModeStopwatchHeaderIndicator_->setObjectName(QStringLiteral("workModeStopwatchHeaderIndicator"));
    workModeStopwatchHeaderIndicator_->setIcon(QIcon(QStringLiteral(":/icons/stopwatch.png")));
    workModeStopwatchHeaderIndicator_->setIconSize(QSize(16, 16));
    workModeStopwatchHeaderIndicator_->setCheckable(true);
    workModeStopwatchHeaderIndicator_->setAutoRaise(true);
    workModeStopwatchHeaderIndicator_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    workModeStopwatchHeaderIndicator_->setStyleSheet(
        QStringLiteral(
            "QToolButton#workModeStopwatchHeaderIndicator {"
            " border: none;"
            " border-radius: 3px;"
            " padding: 0px;"
            " background: transparent;"
            "}"
            "QToolButton#workModeStopwatchHeaderIndicator:hover,"
            "QToolButton#workModeStopwatchHeaderIndicator[headerHover=\"true\"] {"
            " background: rgba(0, 0, 0, 20);"
            "}"
            "QToolButton#workModeStopwatchHeaderIndicator:pressed,"
            "QToolButton#workModeStopwatchHeaderIndicator:checked {"
            " background: rgba(0, 0, 0, 34);"
            "}"));
    header->viewport()->setMouseTracking(true);
    header->viewport()->installEventFilter(this);
    connect(header, &QHeaderView::sectionResized, this, [this](int, int, int) {
        updateWorkModeStopwatchHeaderIndicatorGeometry();
    });
    connect(header, &QHeaderView::sectionMoved, this, [this](int, int, int) {
        updateWorkModeStopwatchHeaderIndicatorGeometry();
    });
    connect(header, &QHeaderView::geometriesChanged, this, [this]() {
        updateWorkModeStopwatchHeaderIndicatorGeometry();
    });
    syncWorkModeStopwatchHeaderIndicator();
    updateWorkModeStopwatchHeaderIndicatorGeometry();
}

void MainWindow::toggleWorkModeStopwatch()
{
    if (workModeStopwatchController_.IsActive())
    {
        clearWorkModeStopwatch();
        return;
    }

    workModeStopwatchController_.Start();
    syncWorkModeStopwatchHeaderIndicator();
    refreshWorkModeStopwatchColumn(true);
}

void MainWindow::clearWorkModeStopwatch()
{
    workModeStopwatchController_.Clear();
    syncWorkModeStopwatchHeaderIndicator();
    refreshWorkModeStopwatchColumn(true);
}

void MainWindow::syncWorkModeStopwatchHeaderIndicator()
{
    if (workModeStopwatchHeaderIndicator_ == nullptr)
        return;

    const bool active = workModeStopwatchController_.IsActive();
    workModeStopwatchHeaderIndicator_->setChecked(active);
    workModeStopwatchHeaderIndicator_->setToolTip(
        active
            ? app::core::utf8::u8s(u8"Остановить и очистить время срабатывания")
            : app::core::utf8::u8s(u8"Запустить отсчёт времени до второго порога"));
    workModeStopwatchHeaderIndicator_->setStatusTip(workModeStopwatchHeaderIndicator_->toolTip());
    updateWorkModeStopwatchHeaderIndicatorGeometry();
}

QHeaderView* MainWindow::workModeTableHeader() const
{
    return (ui_ == nullptr || ui_->workModeTableWidget == nullptr) ? nullptr
                                                                    : ui_->workModeTableWidget->horizontalHeader();
}

bool MainWindow::shouldShowWorkModeStopwatchHeaderIndicator() const
{
    auto* header = workModeTableHeader();
    return ui_ != nullptr &&
           ui_->tabWidget != nullptr &&
           ui_->tabWidget->currentIndex() == Tabs::workModeTab &&
           header != nullptr &&
           kWorkTriggerTimeColumn < ui_->workModeTableWidget->columnCount() &&
           !header->isSectionHidden(kWorkTriggerTimeColumn);
}

bool MainWindow::isWorkModeStopwatchHeaderSection(const QPoint& pos) const
{
    auto* header = workModeTableHeader();
    return shouldShowWorkModeStopwatchHeaderIndicator() &&
           header != nullptr &&
           header->logicalIndexAt(pos) == kWorkTriggerTimeColumn;
}

void MainWindow::setWorkModeStopwatchHeaderHover(bool hovered)
{
    if (workModeStopwatchHeaderIndicator_ == nullptr)
        return;

    if (workModeStopwatchHeaderIndicator_->property("headerHover").toBool() == hovered)
        return;

    workModeStopwatchHeaderIndicator_->setProperty("headerHover", hovered);
    workModeStopwatchHeaderIndicator_->style()->unpolish(workModeStopwatchHeaderIndicator_);
    workModeStopwatchHeaderIndicator_->style()->polish(workModeStopwatchHeaderIndicator_);
    workModeStopwatchHeaderIndicator_->update();
}

QRect MainWindow::workModeStopwatchHeaderIndicatorRect() const
{
    auto* header = workModeTableHeader();
    if (header == nullptr)
        return {};

    const int sectionX = header->sectionViewportPosition(kWorkTriggerTimeColumn);
    const int sectionWidth = header->sectionSize(kWorkTriggerTimeColumn);
    const QSize indicatorSize(20, 20);
    const int x = sectionX + std::max(2, sectionWidth - indicatorSize.width() - 4);
    const int y = std::max(0, (header->height() - indicatorSize.height()) / 2);
    return QRect(QPoint(x, y), indicatorSize);
}

void MainWindow::updateWorkModeStopwatchHeaderIndicatorGeometry()
{
    if (workModeStopwatchHeaderIndicator_ == nullptr)
        return;

    const bool visible = shouldShowWorkModeStopwatchHeaderIndicator();
    workModeStopwatchHeaderIndicator_->setVisible(visible);
    if (!visible)
    {
        setWorkModeStopwatchHeaderHover(false);
        workModeStopwatchHeaderPressArmed_ = false;
        workModeStopwatchHeaderIndicator_->setDown(false);
        if (auto* header = workModeTableHeader(); header != nullptr && header->viewport() != nullptr)
            header->viewport()->unsetCursor();
    }
    if (!visible)
        return;

    const QRect rect = workModeStopwatchHeaderIndicatorRect();
    workModeStopwatchHeaderIndicator_->setFixedSize(rect.size());
    workModeStopwatchHeaderIndicator_->move(rect.topLeft());
    workModeStopwatchHeaderIndicator_->raise();
}

void MainWindow::refreshWorkModeStopwatchColumn(bool force)
{
    if (ui_ == nullptr || ui_->workModeTableWidget == nullptr)
        return;

    auto* table = ui_->workModeTableWidget;
    if (table->columnCount() <= kWorkTriggerTimeColumn)
        return;

    const int activeCount = activePollDeviceCount();
    bool stateChanged = false;
    bool visualsStateChanged = false;
    QVector<device::DeviceSnapshot> snapshots(table->rowCount());
    QVector<app::presentation::models::DeviceUiState> visualStates(table->rowCount());

    const auto currentVisualStateAt = [this](int row) {
        return pollingOrchestrator_.Visuals().CurrentState(
            row,
            excludedRows_,
            [this](int index) {
                return index >= 0 &&
                       index < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.StateAt(index).Connected;
            },
            [this](int index) {
                return index >= 0 &&
                       index < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.IsDeprecatedProtocolAt(index);
            });
    };

    for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount() && row < table->rowCount(); ++row)
    {
        snapshots[row] = deviceSessionManager_.SnapshotAt(row);
        visualStates[row] = currentVisualStateAt(row);
    }

    if (workModeStopwatchController_.IsActive())
    {
        for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount(); ++row)
        {
            if (excludedRows_.contains(row))
                continue;

            const int absoluteAddr = pollBaseAddressCurrent_ + row;
            const bool newlyTriggered = workModeStopwatchController_.RegisterTriggeredIfNeeded(
                absoluteAddr,
                snapshots[row].threshold2OrOverloadStartedMonotonicMs);
            stateChanged = newlyTriggered || stateChanged;

            if (newlyTriggered && visualStates[row].degradedSignalLevel >= 0)
            {
                pollingOrchestrator_.Visuals().ClearRowDegraded(row);
                visualStates[row].degradedSignalLevel = -1;
                visualsStateChanged = true;
            }
        }
    }

    if (visualsStateChanged)
    {
        redrawPollingRows(table);
        for (int row = 0; row < activeCount && row < table->rowCount(); ++row)
            visualStates[row] = currentVisualStateAt(row);
    }

    if (workModeStopwatchController_.ShouldSkipRefresh(force, stateChanged))
        return;

    for (int row = 0; row < table->rowCount(); ++row)
    {
        auto* item = table->item(row, kWorkTriggerTimeColumn);
        if (item == nullptr)
        {
            item = new QTableWidgetItem();
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, kWorkTriggerTimeColumn, item);
        }

        const int absoluteAddr = pollBaseAddressCurrent_ + row;
        const bool showTime =
            row < activeCount &&
            row < deviceSessionManager_.SessionCount() &&
            snapshots[row].data != nullptr &&
            !visualStates[row].noReply;
        const auto presentation = workModeStopwatchController_.PresentRow(
            absoluteAddr,
            showTime,
            excludedRows_.contains(row));

        item->setText(presentation.text);
        QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        fixedFont.setPointSize(table->font().pointSize());
        fixedFont.setWeight(presentation.triggered ? QFont::ExtraBold : QFont::Normal);
        item->setFont(fixedFont);
        item->setForeground(presentation.accented ? QBrush(QColor(168, 92, 0)) : QBrush());

    }

    workModeStopwatchController_.MarkRendered();
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    if (primarySettingsTab_ == nullptr)
        return;

    primarySettingsOrchestrator_.InitializeTabLayout(
        primarySettingsTab_.get(),
        this,
        {
            [this]() { refreshSettingsTabState(); },
            [this]() {
                if (appSettings_ == nullptr)
                    return;
                primarySettingsOrchestrator_.ApplySensorTypeDefaults(
                    activate_,
                    *appSettings_,
                    primarySettingsTab_.get(),
                    &isTempCompTableValid_,
                    [this]() { refreshSettingsTabState(); });
            },
            [this]() {
                isTempCompTableValid_ = primarySettingsOrchestrator_.ValidateTempCompTab(primarySettingsTab_.get());
                refreshSettingsTabState();
            }
        });

    primarySettingsOrchestrator_.SyncUnifiedFromLegacy(activate_, primarySettingsTab_.get());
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

void MainWindow::syncExcludedRowInteractivity()
{
    pollingOrchestrator_.SyncExcludedRowInteractivity({
        ui_->calibrationTableWidget,
        activePollDeviceCount(),
        &excludedRows_,
        [this]() {
            refreshActionButtonsState();
            applyCalibrationSelectionHeaderHighlight();
        }
    });
}

void MainWindow::setPollingRowExcluded(int row, bool exclude)
{
    if (row < 0 || row >= app::orchestration::PollingOrchestrator::kWorkDeviceCount)
        return;

    const int absoluteAddr = pollBaseAddressCurrent_ + row;
    const bool alreadyExcluded = excludedRows_.contains(row);
    if (exclude == alreadyExcluded)
        return;

    pollingOrchestrator_.Visuals().ClearRowStale(row);

    if (exclude)
    {
        if (!excludedAbsoluteAddrs_.contains(absoluteAddr))
            excludedAbsoluteAddrs_.append(absoluteAddr);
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
        excludedAbsoluteAddrs_.removeAll(absoluteAddr);
        excludedRows_.removeAll(row);
        pollingOrchestrator_.Visuals().SetNoReply(row, false);
        pollingOrchestrator_.Signals().MarkSuccess(absoluteAddr);
        if (row < ui_->workModeTableWidget->rowCount())
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->workModeTableWidget, row, ::ui::theme::kNormal);
        if (row < ui_->calibrationTableWidget->rowCount())
            pollingOrchestrator_.RowStylePresenter().SetRowColor(ui_->calibrationTableWidget, row, ::ui::theme::kNormal);
    }

    // If the user excluded the currently processed row, abort the active session
    // and immediately drain the shared bus before polling advances to the next row.
    if (exclude &&
        row == workflow_.pollIndex &&
        (workflow_.currentMode == app::workflow::Mode::WaitConnect ||
         workflow_.currentMode == app::workflow::Mode::WaitResponse))
    {
        deviceSessionManager_.DisconnectAt(row);
        workflow_.resetWaitConnectState();
        workflow_.currentMode = app::workflow::Mode::SendRequestData;
        pollingOrchestrator_.Cadence().CompleteCycle(false);
    }

    pollingOrchestrator_.Signals().UpdateCellsForRow(row, absoluteAddr, activePollDeviceCount(), excludedRows_);

    applyPollingRowVisibility();
}

void MainWindow::rebuildVisibleExcludedRows()
{
    excludedRows_.clear();

    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < app::orchestration::PollingOrchestrator::kWorkDeviceCount; ++row)
    {
        if (row >= activeCount)
        {
            excludedRows_.append(row);
            continue;
        }

        const int absoluteAddr = pollBaseAddressCurrent_ + row;
        if (excludedAbsoluteAddrs_.contains(absoluteAddr))
            excludedRows_.append(row);
    }
}

bool MainWindow::hasAnyConnectedPolledDevice()
{
    const int activeCount = activePollDeviceCount();
    for (int row = 0; row < activeCount && row < deviceSessionManager_.SessionCount(); ++row)
    {
        if (excludedRows_.contains(row))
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
    if (excludedRows_.contains(row))
        return false;
    if (!deviceSessionManager_.StateAt(row).Connected)
        return false;
    if (calibrationOrchestrator_.CurrentGasMix() == GasMixTable::GasMix3 &&
        deviceSessionManager_.GasTypeAt(row) == FLAG_CO_TYPE)
        return false;
    return true;
}

void MainWindow::refreshActionButtonsState()
{
    calibrationOrchestrator_.RefreshActionButtons({
        ui_->calibrateSelectedButton,
        ui_->tempCorrButton,
        ui_->calibrationTableWidget != nullptr ? ui_->calibrationTableWidget->selectionModel() : nullptr,
        hasAnyConnectedPolledDevice(),
        std::min(activePollDeviceCount(), deviceSessionManager_.SessionCount()),
        [this](int row) { return canCalibratePollingRow(row); }
    });
}

void MainWindow::applyCalibrationSelectionHeaderHighlight()
{
    pollingOrchestrator_.ApplyHeaderHighlight(
        ui_->calibrationTableWidget,
        ui_->calibrationTableWidget != nullptr ? ui_->calibrationTableWidget->selectionModel() : nullptr,
        workflow_.pollIndex,
        excludedRows_,
        palette().color(QPalette::WindowText),
        palette().color(QPalette::Base),
        ::ui::theme::kRequest,
        ::ui::theme::kRequest);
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
    const bool enabled = (appSettings_ != nullptr) ? appSettings_->App().signalStatsEnabled : true;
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
        emit dataSent(0, app::core::utf8::u8s(u8"Ошибка: COM-порт закрыт"), false);
        return;
    }

    operationOrchestrator_.BeginBroadcastResetAll({
        app::orchestration::PollingOrchestrator::kPollDriverTickMs,
        app::orchestration::PollingOrchestrator::kBroadcastResetPollHoldMs,
        pollTimer_,
        &workflow_,
        &operationQueue_,
        &pollingOrchestrator_.Cadence(),
        &deviceSessionManager_,
        &pollDriverFeature_,
        &statusBarCoordinator_,
        [this]() {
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
        }
    });
}

std::optional<int> MainWindow::activePollingRowForAbsoluteAddr(int absoluteAddr) const
{
    const int baseAddr = pollBaseAddressCurrent_;
    const int row = absoluteAddr - baseAddr;
    const int activeCount = activePollDeviceCount();
    if (row < 0 || row >= activeCount ||
        row >= app::orchestration::PollingOrchestrator::kWorkDeviceCount)
        return std::nullopt;
    return row;
}

bool MainWindow::isAbsoluteAddrInActivePollRange(int absoluteAddr) const
{
    return activePollingRowForAbsoluteAddr(absoluteAddr).has_value();
}

void MainWindow::openTrendWindowForPollingRow(int row, int column)
{
    Q_UNUSED(column)

    if (excludedRows_.contains(row))
        return;

    pollingOrchestrator_.OpenTrendWindowForRow({
        row,
        app::orchestration::PollingOrchestrator::kWorkDeviceCount,
        pollBaseAddressCurrent_,
        [this](int index) { return deviceSessionManager_.ResultAt(index); }
    });
}

void MainWindow::showResetDeviceMenu(uint addr)
{
    operationOrchestrator_.QueueResetDevice({
        addr,
        &workflow_,
        &operationQueue_,
        &pollingOrchestrator_.Cadence(),
        [this, addr]() {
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
                pollingOrchestrator_.Signals().UpdateCellsForRow(
                    row,
                    static_cast<int>(addr),
                    activePollDeviceCount(),
                    excludedRows_);
            }
        },
        this
    });
}

void MainWindow::showResetCalibrationMenu(uint absoluteAddr)
{
    const int index = static_cast<int>(absoluteAddr) - pollBaseAddressCurrent_;
    if (index < 0 || index >= activePollDeviceCount() || index >= deviceSessionManager_.SessionCount())
        return;

    auto buff = deviceSessionManager_.ResultAt(index);

    if(buff == nullptr) return;

    QString text = app::core::utf8::u8s(u8"Вы уверены, что хотите сбросить градуировку прибора № %1?");

    int r = QMessageBox::question(this, nullptr, text.arg(absoluteAddr),
                                  QMessageBox::Ok, QMessageBox::Cancel);
    if(r == QMessageBox::Ok)
    {
        markPollingRowStaleForWrite(index);
        operationOrchestrator_.EnqueueLoading(
            operationQueue_,
            app::workflow::Mode::ResetCalibration,
            static_cast<uint32_t>(index),
            this);
    }
}

void MainWindow::startTemperatureCorrection()
{
    const auto plan =
        calibrationOrchestrator_.BuildTemperatureCorrectionPlan(
            app::orchestration::PollingOrchestrator::kCalibrationDeviceCount,
            excludedRows_);
    if (!plan.ShouldStart())
        return;

    operationOrchestrator_.EnqueueProgress(
        operationQueue_,
        app::workflow::Mode::WriteTempData,
        std::nullopt,
        app::core::utf8::u8s(u8"Корректировка температуры"),
        plan.progressTotal,
        this);
}

void MainWindow::redrawPollingTableForTab(int tabIndex)
{
    pollingOrchestrator_.RedrawTableForTab({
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
                       deviceSessionManager_.StateAt(row).Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.IsDeprecatedProtocolAt(row);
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
                       deviceSessionManager_.StateAt(row).Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.IsDeprecatedProtocolAt(row);
            },
            [this]() { applyCalibrationSelectionHeaderHighlight(); }
        }
    });
}

void MainWindow::redrawPollingRows(QTableWidget* table)
{
    pollingOrchestrator_.RedrawRows({
        table,
        workflow_.pollIndex,
        &excludedRows_,
        &pollingOrchestrator_.Visuals(),
        &pollingOrchestrator_.RowStylePresenter(),
        [this](int row) {
            return row >= 0 &&
                   row < deviceSessionManager_.SessionCount() &&
                   deviceSessionManager_.StateAt(row).Connected;
        },
        [this](int row) {
            return row >= 0 &&
                   row < deviceSessionManager_.SessionCount() &&
                   deviceSessionManager_.IsDeprecatedProtocolAt(row);
        },
        table == ui_->calibrationTableWidget
            ? std::function<void()>([this]() { applyCalibrationSelectionHeaderHighlight(); })
            : std::function<void()>()
    });
}

void MainWindow::redrawAllPollingTables()
{
    pollingOrchestrator_.RedrawAllTables({
        {
            ui_->workModeTableWidget,
            workflow_.pollIndex,
            &excludedRows_,
            &pollingOrchestrator_.Visuals(),
            &pollingOrchestrator_.RowStylePresenter(),
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.StateAt(row).Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.IsDeprecatedProtocolAt(row);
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
                       deviceSessionManager_.StateAt(row).Connected;
            },
            [this](int row) {
                return row >= 0 &&
                       row < deviceSessionManager_.SessionCount() &&
                       deviceSessionManager_.IsDeprecatedProtocolAt(row);
            },
            [this]() { applyCalibrationSelectionHeaderHighlight(); }
        }
    });
}

void MainWindow::tickRangeWriteOperation(int baseAddr)
{
    operationOrchestrator_.TickRangeWrite(
        {
            baseAddr,
            &workflow_,
            &excludedRows_,
            &deviceSessionManager_,
            &calibrationOrchestrator_,
            &activate_,
            appSettings_.get(),
            activePollDeviceCount(),
            ui_->TempSpinBox->value(),
            ::ui::theme::kDefaultLife,
            app::orchestration::PollingOrchestrator::kResetCalibrationDrainTicks,
            [this]() { refreshActionButtonsState(); },
            [this](int index) {
                return operationOrchestrator_.EnsureExclusiveWriteWindow(
                    workflow_,
                    deviceSessionManager_,
                    index);
            },
            [this]() { return isBusIdle(); },
            [this](bool success) { emitVerifyDataForCurrentOperation(success); },
            [this](int row) { markPollingRowStaleForWrite(row); },
            [this](int row) { return deviceSessionManager_.TempCorrWriteScopeAt(row); },
            [this](int row) { return deviceSessionManager_.ProtocolNameAt(row); },
            [this]() {
                pollingOrchestrator_.Visuals().PreserveRowsForActiveRange(
                    activePollDeviceCount(),
                    excludedRows_,
                    [this](int row) {
                        return pollingOrchestrator_.Visuals().CurrentState(
                            row,
                            excludedRows_,
                            [this](int targetRow) {
                                return targetRow >= 0 &&
                                       targetRow < deviceSessionManager_.SessionCount() &&
                                       deviceSessionManager_.StateAt(targetRow).Connected;
                            },
                            [this](int targetRow) {
                                return targetRow >= 0 &&
                                       targetRow < deviceSessionManager_.SessionCount() &&
                                       deviceSessionManager_.IsDeprecatedProtocolAt(targetRow);
                            });
                    });
            },
            [this]() { operationOrchestrator_.ReleaseExclusiveWriteWindow(workflow_); },
            [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
            [this]() { emitEndDataSendingForCurrentOperation(); },
            [this](const QString& text) {
                pollingOrchestrator_.Status().SetOperationPending(statusBarCoordinator_, text);
            },
            [this](int baseAddr) {
                operationOrchestrator_.TickResetDevice({
                    baseAddr,
                    app::orchestration::PollingOrchestrator::kResetDeviceTimeoutTicks,
                    &workflow_,
                    &deviceSessionManager_,
                    [this](const QString& text, bool success) {
                        emitDataSentForCurrentOperation(text, success);
                    },
                    [this]() { emitEndDataSendingForCurrentOperation(); },
                    [this](const QString& text) {
                        pollingOrchestrator_.Status().SetOperationPending(statusBarCoordinator_, text);
                    },
                    [this]() {
                        pollDriverFeature_.SchedulePollingResumeDelay(
                            QDateTime::currentMSecsSinceEpoch(),
                            app::orchestration::PollingOrchestrator::kBroadcastResetPollHoldMs);
                    }
                });
            },
            [this]() { resetAllDevices(); }
        },
        calibrationOrchestrator_);
}

void MainWindow::togglePollingRowInclusion(int row)
{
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
    refreshWorkModeStopwatchColumn(true);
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

    if (primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->HandleViewportEvent(watched, event);
        primarySettingsTab_->HandleSpinSyncArming(watched, event, kPrimarySpinButtonWidthPx);
    }

    if (handlePollingHeaderBulkExcludeEvent(watched, event))
        return true;

    if (handleWorkModeStopwatchHeaderEvent(watched, event))
        return true;

    if (handleCalibrationHeaderCtrlSelection(watched, event))
        return true;

    const app::presentation::controllers::HeaderDragSelectionController::Context context{
        ui_->workModeTableWidget->verticalHeader(),
        ui_->calibrationTableWidget->verticalHeader(),
        [this](QHeaderView*) { return activePollDeviceCount(); },
        [this](int row, QHeaderView*) { return excludedRows_.contains(row); },
        [this](int row, QHeaderView*, bool exclude) { setPollingRowExcluded(row, exclude); },
        [this](int row, QHeaderView*) { togglePollingRowInclusion(row); },
        [this](QHeaderView*) {
            const int tabIndex = ui_->tabWidget->currentIndex();
            redrawPollingTableForTab(tabIndex);
            syncExcludedRowInteractivity();
            if (tabIndex == Tabs::calibrationTab)
                refreshCalibrationSelection();
        }};
    if (pollingOrchestrator_.HandleHeaderDragEvent(watched, event, context))
        return true;

    return QMainWindow::eventFilter(watched, event);
}

int MainWindow::excludeDisconnectedPollingRows()
{
    int excludedCount = 0;
    const int activeCount = std::min(activePollDeviceCount(), deviceSessionManager_.SessionCount());
    for (int row = 0; row < activeCount; ++row)
    {
        if (excludedRows_.contains(row) || deviceSessionManager_.StateAt(row).Connected)
            continue;

        setPollingRowExcluded(row, true);
        ++excludedCount;
    }

    redrawAllPollingTables();
    syncExcludedRowInteractivity();
    refreshActionButtonsState();
    if (ui_ != nullptr && ui_->tabWidget != nullptr && ui_->tabWidget->currentIndex() == Tabs::calibrationTab)
        refreshCalibrationSelection();
    refreshWorkModeStopwatchColumn(true);

    return excludedCount;
}

bool MainWindow::handlePollingHeaderBulkExcludeEvent(QObject* watched, QEvent* event)
{
    if (event == nullptr || event->type() != QEvent::MouseButtonDblClick)
        return false;

    auto* mouseEvent = static_cast<QMouseEvent*>(event);
    if (mouseEvent->button() != Qt::RightButton)
        return false;

    auto* workHeader = ui_ != nullptr && ui_->workModeTableWidget != nullptr ? ui_->workModeTableWidget->horizontalHeader()
                                                                             : nullptr;
    auto* calibrationHeader =
        ui_ != nullptr && ui_->calibrationTableWidget != nullptr ? ui_->calibrationTableWidget->horizontalHeader() : nullptr;
    const bool matchesWork = workHeader != nullptr && workHeader->viewport() == watched;
    const bool matchesCalibration = calibrationHeader != nullptr && calibrationHeader->viewport() == watched;
    if (!matchesWork && !matchesCalibration)
        return false;

    const int excludedCount = excludeDisconnectedPollingRows();
    statusBarCoordinator_.SetQuery(
        excludedCount > 0 ? app::core::utf8::u8s(u8"Из опроса исключены строки в обрыве: %1").arg(excludedCount)
                          : app::core::utf8::u8s(u8"Строки в обрыве для исключения не найдены"));
    return true;
}

bool MainWindow::handleWorkModeStopwatchHeaderEvent(QObject* watched, QEvent* event)
{
    auto* header = workModeTableHeader();
    if (header == nullptr || header->viewport() == nullptr || watched != header->viewport())
        return false;

    switch (event->type())
    {
    case QEvent::MouseMove:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const bool overSection = isWorkModeStopwatchHeaderSection(mouseEvent->pos());
        setWorkModeStopwatchHeaderHover(overSection);
        header->viewport()->setCursor(overSection ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (workModeStopwatchHeaderPressArmed_ && workModeStopwatchHeaderIndicator_ != nullptr)
            workModeStopwatchHeaderIndicator_->setDown(overSection);
        return false;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !isWorkModeStopwatchHeaderSection(mouseEvent->pos()))
            return false;

        workModeStopwatchHeaderPressArmed_ = true;
        setWorkModeStopwatchHeaderHover(true);
        if (workModeStopwatchHeaderIndicator_ != nullptr)
            workModeStopwatchHeaderIndicator_->setDown(true);
        return true;
    }
    case QEvent::MouseButtonRelease:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !workModeStopwatchHeaderPressArmed_)
            return false;

        workModeStopwatchHeaderPressArmed_ = false;
        const bool overSection = isWorkModeStopwatchHeaderSection(mouseEvent->pos());
        if (workModeStopwatchHeaderIndicator_ != nullptr)
            workModeStopwatchHeaderIndicator_->setDown(false);
        setWorkModeStopwatchHeaderHover(overSection);
        header->viewport()->setCursor(overSection ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (overSection)
            toggleWorkModeStopwatch();
        return true;
    }
    case QEvent::Leave:
        workModeStopwatchHeaderPressArmed_ = false;
        if (workModeStopwatchHeaderIndicator_ != nullptr)
            workModeStopwatchHeaderIndicator_->setDown(false);
        setWorkModeStopwatchHeaderHover(false);
        header->viewport()->unsetCursor();
        return false;
    default:
        return false;
    }
}

void MainWindow::tabChanged(int index)
{
    if (index != Tabs::settingsTab)
        cancelPrimaryReadRequest();

    if (index == Tabs::settingsTab && primarySettingsTab_ != nullptr)
        primarySettingsTab_->ClearActionFeedback();

    pollingOrchestrator_.HandleUiTabChanged({
        index,
        pollBaseAddressCurrent_,
        activePollDeviceCount(),
        pollTimer_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &excludedRows_,
        &workflow_,
        &deviceSessionManager_,
        &pollDriverFeature_,
        [this](QTableWidget* table, bool clear) { resetTableVHeader(table, clear); },
        [this]() { redrawAllPollingTables(); },
        [this](QTableWidget* table) { redrawPollingRows(table); },
        [this]() { refreshSignalCellsForCurrentRange(); },
        [this]() { syncExcludedRowInteractivity(); },
        [this]() { applyPolledDeviceCountToTables(); },
        [this]() { refreshCalibrationSelection(); },
        [this]() { updateAddressControlPanel(); },
        [this]() { refreshActionButtonsState(); }
    }, lastTabIndex_);

    syncWorkModeStopwatchHeaderIndicator();
    updateWorkModeStopwatchHeaderIndicatorGeometry();
    if (index == Tabs::workModeTab)
        refreshWorkModeStopwatchColumn(true);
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
    if (app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex < 0 ||
        app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex >= deviceSessionManager_.SessionCount())
        return;
    deviceSessionManager_.DisconnectAt(app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex);
    updateAddressControlPanel();
}

void MainWindow::onPollBaseAddressChanged(int value)
{
    pollingOrchestrator_.HandleUiPollBaseAddressChanged({
        value,
        &pollBaseAddressCurrent_,
        &deviceSessionManager_,
        [this]() { rebuildVisibleExcludedRows(); },
        [this]() {
            pollingOrchestrator_.SyncSystemInfoPermissions({
                activate_.HasAccess(app::core::access_keys::kCalibration),
                activate_.HasAccess(app::core::access_keys::kSensorResource),
                activate_.HasAccess(app::core::access_keys::kSensorResource),
                [this](int absoluteAddr) { return isAbsoluteAddrInActivePollRange(absoluteAddr); }
            });
        },
        [this]() { tabChanged(ui_->tabWidget->currentIndex()); },
        [this]() { restorePollingRowsForCurrentRange(); },
        [this]() { refreshSignalCellsForCurrentRange(); },
        [this]() { updateAddressControlPanel(); }
    });
}

void MainWindow::startCalibration()
{
    const auto plan = calibrationOrchestrator_.BuildCalibrationBatchPlan(
        ui_->calibrationTableWidget != nullptr ? ui_->calibrationTableWidget->selectionModel() : nullptr,
        activePollDeviceCount(),
        app::orchestration::PollingOrchestrator::kCalibrationDeviceCount,
        excludedRows_,
        [this](int row) { return canCalibratePollingRow(row); });
    if (!plan.ShouldStart())
        return;

    operationOrchestrator_.ResetRangeWriteBatchState(workflow_);
    operationOrchestrator_.CalibrationTargetRows() = plan.targetRows;

    operationOrchestrator_.EnqueueProgress(
        operationQueue_,
        app::workflow::Mode::WriteCalibAll,
        std::nullopt,
        app::core::utf8::u8s(u8"Градуировка датчиков"),
        plan.progressTotal,
        this);
}

void MainWindow::startWriteOperation()
{
    if (ui_->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        const int operationId = operationOrchestrator_.AllocateOperationId();
        operationOrchestrator_.ShowLoading(operationId, this);
        if (primarySettingsTab_ != nullptr)
        {
            primarySettingsTab_->SetActionFeedback(
                app::core::utf8::u8s(u8"Подготовка записи настроек..."),
                app::ui::tabs::PrimarySettingsTab::FeedbackTone::Info);
        }
        handleSettingsTabWrite(operationId);
    }
    else
    {
        int targetRow = -1;
        if (ui_->calibrationTableWidget != nullptr && ui_->calibrationTableWidget->selectionModel() != nullptr)
        {
            const auto selectedRows = ui_->calibrationTableWidget->selectionModel()->selectedRows();
            if (selectedRows.size() > 1)
            {
                showActionResultToast(app::core::utf8::u8s(u8"Для записи выберите один датчик."), false);
                return;
            }
            if (selectedRows.size() == 1)
                targetRow = selectedRows.front().row();
        }

        if (targetRow < 0 && ui_->calibrationTableWidget != nullptr)
            targetRow = ui_->calibrationTableWidget->currentRow();

        if (targetRow < 0 || targetRow >= activePollDeviceCount() || excludedRows_.contains(targetRow) ||
            !canCalibratePollingRow(targetRow))
        {
            showActionResultToast(app::core::utf8::u8s(u8"Выберите доступный датчик для записи."), false);
            return;
        }

        const int operationId = operationOrchestrator_.AllocateOperationId();
        operationOrchestrator_.ShowLoading(operationId, this);
        handleCalibrationTabWrite(operationId, targetRow);
    }
}

void MainWindow::handleSettingsTabWrite(int uiOperationId)
{
    primarySettingsOrchestrator_.StartWrite({
        &activate_,
        primarySettingsTab_.get(),
        ui_->resetCheckBox->isChecked(),
        ui_->sensorResourceSpinBox->value(),
        &isPrimarySettingsTableValid_,
        &isTempCompTableValid_,
        &pendingPrimarySettings_,
        &pendingTempCompSettings_,
        &shouldWriteTempCompAfterPrimary_,
        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
        [this, uiOperationId]() {
            operationOrchestrator_.Enqueue(
                operationQueue_,
                app::workflow::Mode::WriteSettings,
                std::nullopt,
                uiOperationId);
        }
    });
}

void MainWindow::handleCalibrationTabWrite(int uiOperationId, int row)
{
    operationOrchestrator_.Enqueue(
        operationQueue_,
        app::workflow::Mode::WriteCalib,
        static_cast<uint32_t>(row),
        uiOperationId);
}

void MainWindow::emitVerifyDataForCurrentOperation(bool success)
{
    const auto mode = workflow_.currentMode;
    const int row = static_cast<int>(workflow_.deviceAddr);
    const bool keepPollingRowStale =
        shouldKeepPollingRowStaleAfterOperation(mode) &&
        row >= 0 &&
        row < activePollDeviceCount() &&
        row < deviceSessionManager_.SessionCount();

    const int operationId = std::max(0, workflow_.state.uiOperationId);
    emit verifyData(operationId, success);

    if (keepPollingRowStale)
        markPollingRowStaleForWrite(row);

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
    workflow_.state.suppressActionResultTooltip = false;
}

void MainWindow::showTempCompChartForRow(int row)
{
    if (row < 0 ||
        row >= app::orchestration::PollingOrchestrator::kWorkDeviceCount ||
        row >= deviceSessionManager_.SessionCount())
        return;

    const int absoluteAddr = pollBaseAddressCurrent_ + row;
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
    pollingOrchestrator_.ShowTempCompChart(context);
}

void MainWindow::cancelPrimaryReadRequest()
{
    primarySettingsOrchestrator_.CancelRead(
        primarySettingsTab_.get(),
        [this]() { operationOrchestrator_.ReleaseExclusiveWriteWindow(workflow_); });
}

void MainWindow::startPrimarySettingsRead()
{
    const int index = app::orchestration::PollingOrchestrator::kDedicatedDeviceSessionIndex;
    if (index < 0 || index >= deviceSessionManager_.SessionCount())
        return;

    primarySettingsOrchestrator_.StartRead({
        this,
        Tabs::settingsTab,
        index,
        deviceSessionManager_.SessionCount(),
        settingsAddressCurrent_,
        25,
        80,
        &activate_,
        primarySettingsTab_.get(),
        &pollingOrchestrator_.Status(),
        &statusBarCoordinator_,
        [this]() {
            return ui_->tabWidget->currentIndex();
        },
        [this](int targetIndex) {
            return operationOrchestrator_.EnsureExclusiveWriteWindow(
                workflow_,
                deviceSessionManager_,
                targetIndex);
        },
        [this](int sessionIndex) -> device::IDeviceSession* {
            if (sessionIndex < 0 || sessionIndex >= deviceSessionManager_.SessionCount())
                return nullptr;
            return &deviceSessionManager_.SessionAt(sessionIndex);
        },
        [this]() { operationOrchestrator_.ReleaseExclusiveWriteWindow(workflow_); },
        [this]() { refreshSettingsWriteAvailability(); },
        [this](bool success) { emitVerifyDataForCurrentOperation(success); }
    });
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
    connect(ui_->writeSettingsButton, &QPushButton::clicked, this, &MainWindow::startWriteOperation);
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
                if (table == ui_->workModeTableWidget && section == kWorkTriggerTimeColumn)
                    return;
                toggleHideExcludedRowsInTables();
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

    calibrationOrchestrator_.SetGasMixTableValues(*appSettings_, ui_->methaneTableWidget, ui_->carbonMonoxideTableWidget);
}

void MainWindow::refreshCalibrationSelection()
{
    calibrationOrchestrator_.RefreshGasMixSelection(
        ui_->setGasMix1RadioButton->isChecked(),
        ui_->setGasMix2RadioButton->isChecked(),
        ui_->setGasMix3RadioButton->isChecked(),
        [this](bool enable) { ui_->calibrateSelectedButton->setProperty("gas_enabled", enable); },
        [this]() {
            refreshActionButtonsState();
            applyCalibrationSelectionHeaderHighlight();
        });
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    const bool showTooltip =
        !workflow_.state.suppressActionResultTooltip &&
        workflow_.currentMode != app::workflow::Mode::ResetDevice;
    pollingOrchestrator_.Status().ShowActionResultToast(this, statusBarCoordinator_, text, success, showTooltip);

    if (ui_->tabWidget->currentIndex() == Tabs::settingsTab && primarySettingsTab_ != nullptr)
    {
        primarySettingsTab_->SetActionFeedback(
            text,
            success ? app::ui::tabs::PrimarySettingsTab::FeedbackTone::Success
                    : app::ui::tabs::PrimarySettingsTab::FeedbackTone::Error);
    }
}

bool MainWindow::isBusIdle()
{
    return deviceSessionManager_.IsTransportIdle();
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
    const auto state = primarySettingsOrchestrator_.ValidateSettingsTab(activate_, primarySettingsTab_.get());
    isTempCompTableValid_ = state.tempCompTableOk;
    refreshSensorResourceWriteState();
    isPrimarySettingsTableValid_ = state.settingsTableOk && isSensorResourceWritable();
    ui_->writeSettingsButton->setEnabled(isPrimarySettingsTableValid_);
}

void MainWindow::openSettingsWindow()
{
    activationUiFeature_.ShowSettingsWindow(appSettings_.get(), this, [this]() { applySignalStatsSettings(); });
}

app::features::PortLifecycleFeature::Context MainWindow::makePortLifecycleContext(bool startRequested)
{
    app::features::PortLifecycleFeature::Context context{};
    context.startRequested = startRequested;
    context.portName = appSettings_->App().portName;
    context.legacyProtocolEnabled = appSettings_->App().legacyProtocolEnabled;
    context.settingsTabIndex = Tabs::settingsTab;
    context.defaultSettingsAddress = settingsAddressCurrent_;
    context.defaultPollDeviceCount = pollDeviceCountCurrent_;
    context.defaultPollBaseAddress = pollBaseAddressCurrent_;
    context.autoReconnectIntervalTicks = app::orchestration::PollingOrchestrator::kAutoReconnectIntervalTicks;
    context.actionStart = ui_->actionStart;
    context.actionResetDevices = ui_->actionResetDevices;
    context.actionSettings = ui_->actionSettings;
    context.actionLicenseKey = ui_->actionLicenseKey;
    context.tabWidget = ui_->tabWidget;
    context.workToolbarContainer = ui_->workToolbarContainer;
    context.deviceSessionManager = &deviceSessionManager_;
    context.pollingOrchestrator = &pollingOrchestrator_;
    context.operationQueue = &operationQueue_;
    context.workflow = &workflow_;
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
    context.releaseExclusiveWriteWindow = [this]() { operationOrchestrator_.ReleaseExclusiveWriteWindow(workflow_); };
    context.showOpenPortError = [this](const QString& text) {
        QMessageBox::critical(this, nullptr, text, QMessageBox::Ok);
    };
    return context;
}

void MainWindow::togglePortConnection()
{
    const bool startRequested = ui_ != nullptr && ui_->actionStart != nullptr && ui_->actionStart->isChecked();
    portLifecycleFeature_.HandleStartStop(makePortLifecycleContext(startRequested));
    clearWorkModeStopwatch();
}

void MainWindow::tryAutoReconnectPort()
{
    portLifecycleFeature_.TryAutoReconnect(makePortLifecycleContext(ui_->actionStart->isChecked()));
}

void MainWindow::timerOverflow()
{
    pollingOrchestrator_.TickUi({
        deviceSessionManager_.IsPortOpen(),
        ui_->tabWidget->currentIndex(),
        settingsAddressCurrent_,
        pollBaseAddressCurrent_,
        activePollDeviceCount(),
        appSettings_ != nullptr ? appSettings_->App().legacyProtocolEnabled : true,
        activate_.HasAccess(app::core::access_keys::kTempComp),
        isTempCompTableValid_,
        this,
        pollTimer_,
        ui_->workModeTableWidget,
        ui_->calibrationTableWidget,
        &excludedRows_,
        &workflow_,
        &deviceSessionManager_,
        &operationQueue_,
        &operationQueuePresenter_,
        &statusBarCoordinator_,
        &pollDriverFeature_,
        &primarySettingsOrchestrator_,
        &operationOrchestrator_,
        primarySettingsTab_.get(),
        &pendingPrimarySettings_,
        &pendingTempCompSettings_,
        &shouldWriteTempCompAfterPrimary_,
        [this]() { tryAutoReconnectPort(); },
        [this]() { refreshActionButtonsState(); },
        [this]() { refreshCalibrationSelection(); },
        [this](QTableWidget* table) { redrawPollingRows(table); },
        [this](int addr) { tickRangeWriteOperation(addr); },
        [this](int absoluteAddr, int row, bool noReply, bool deprecatedProtocol) {
            cachePollingRowState(absoluteAddr, row, noReply, deprecatedProtocol);
        },
        [this](bool success) { emitVerifyDataForCurrentOperation(success); },
        [this](const QString& text, bool success) { emitDataSentForCurrentOperation(text, success); },
        [this]() { emitEndDataSendingForCurrentOperation(); }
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
    context.closeDeviceWindows = [this]() { pollingOrchestrator_.CloseAllWindows(); };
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
    delete ui_;
}

void MainWindow::applyVerticalMaximize()
{
#ifdef Q_OS_WIN
    const HWND hwnd = HWND(winId());
    QRect restoreGeometry = verticalMaximizeRestoreGeometry_;
    if (!restoreGeometry.isValid() || restoreGeometry.isEmpty())
        restoreGeometry = nativeWindowRect(hwnd);
    if (!restoreGeometry.isValid() || restoreGeometry.isEmpty())
        return;

    const QRect available = nativeWorkAreaForWindow(hwnd);
    if (!available.isValid() || available.isEmpty())
        return;

    const QRect targetFrame = clampFrameToAvailable(
        QRect(restoreGeometry.left(), available.top(), restoreGeometry.width(), available.height()),
        available);

    handlingVerticalMaximize_ = true;
    setNativeFrameRect(hwnd, targetFrame);
    handlingVerticalMaximize_ = false;
    verticalMaximized_ = true;
#else
    QRect restoreGeometry = verticalMaximizeRestoreGeometry_;
    if (!restoreGeometry.isValid() || restoreGeometry.isEmpty())
        restoreGeometry = frameGeometry();
    if (!restoreGeometry.isValid() || restoreGeometry.isEmpty())
        return;

    QScreen* targetScreen = screen();
    if (targetScreen == nullptr)
        targetScreen = QGuiApplication::primaryScreen();
    if (targetScreen == nullptr)
        return;

    const QRect available = targetScreen->availableGeometry();
    if (!available.isValid() || available.isEmpty())
        return;

    const QRect targetFrame = clampFrameToAvailable(
        QRect(restoreGeometry.left(), available.y(), restoreGeometry.width(), available.height()),
        available);

    handlingVerticalMaximize_ = true;
#ifdef Q_OS_WIN
    ::SetWindowPos(HWND(winId()),
                   nullptr,
                   targetFrame.left(),
                   targetFrame.top(),
                   targetFrame.width(),
                   targetFrame.height(),
                   SWP_NOZORDER | SWP_NOACTIVATE);
#else
    setGeometry(targetFrame);
#endif
    handlingVerticalMaximize_ = false;
    verticalMaximized_ = true;
#endif
}

void MainWindow::restoreVerticalMaximize()
{
    if (!verticalMaximizeRestoreGeometry_.isValid() || verticalMaximizeRestoreGeometry_.isEmpty())
        return;

#ifdef Q_OS_WIN
    const HWND hwnd = HWND(winId());
    handlingVerticalMaximize_ = true;
    setNativeFrameRect(hwnd, verticalMaximizeRestoreGeometry_);
    handlingVerticalMaximize_ = false;
#else
    handlingVerticalMaximize_ = true;
    setGeometry(verticalMaximizeRestoreGeometry_);
    handlingVerticalMaximize_ = false;
#endif
    verticalMaximized_ = false;
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    Q_UNUSED(eventType);
    if (message == nullptr || handlingVerticalMaximize_)
        return QMainWindow::nativeEvent(eventType, message, result);

    auto* msg = static_cast<MSG*>(message);
    if (msg->message == WM_SYSCOMMAND)
    {
        const UINT command = (static_cast<UINT>(msg->wParam) & 0xFFF0u);
        if (command == SC_MAXIMIZE)
        {
            if (verticalMaximized_)
                restoreVerticalMaximize();
            else
            {
                verticalMaximizeRestoreGeometry_ = nativeWindowRect(HWND(winId()));
                applyVerticalMaximize();
            }
            if (result != nullptr)
                *result = 0;
            return true;
        }
        if (command == SC_RESTORE && verticalMaximized_)
        {
            restoreVerticalMaximize();
            if (result != nullptr)
                *result = 0;
            return true;
        }
    }
#else
    Q_UNUSED(eventType);
    Q_UNUSED(message);
    Q_UNUSED(result);
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::moveEvent(QMoveEvent* event)
{
    QMainWindow::moveEvent(event);
    updateWorkModeStopwatchHeaderIndicatorGeometry();
    if (!verticalMaximized_ && !handlingVerticalMaximize_)
#ifdef Q_OS_WIN
        verticalMaximizeRestoreGeometry_ = nativeWindowRect(HWND(winId()));
#else
        verticalMaximizeRestoreGeometry_ = frameGeometry();
#endif
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    updateWorkModeStopwatchHeaderIndicatorGeometry();
    if (!verticalMaximized_ && !handlingVerticalMaximize_)
#ifdef Q_OS_WIN
        verticalMaximizeRestoreGeometry_ = nativeWindowRect(HWND(winId()));
#else
        verticalMaximizeRestoreGeometry_ = frameGeometry();
#endif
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



