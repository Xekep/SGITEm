#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <array>
#include <memory>
#include <optional>
#include <typeinfo>
#include <QMenu>
#include <QApplication>
#include <QMainWindow>
#include <QWidgetAction>
#include <QToolTip>
#include <QModelIndex>
#include <QMessageBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QByteArray>
#include <QMap>
#include <QString>
#include <QComboBox>
#include <QSpinBox>
#include <QShortcut>
#include <QStackedWidget>
#include <QPushButton>
#include <QTimer>
#include <QVector>
#include "app/ui/windows/settingswindow.h"
#include "app/ui/windows/activatewindow.h"
#include "app/core/settings.h"
#include "app/core/ledindicator.h"
#include "app/core/pollsignalstats.h"
#include "app/core/pollingprobescheduler.h"
#include "app/ui/windows/loadingwindow.h"
#include "app/ui/windows/aboutwindow.h"
#include "app/features/devicewindows/devicewindowsfeature.h"
#include "app/features/primarysettings/primarysettingsfeature.h"
#include "device/devicebackend.h"
#include "device/devicesession.h"
#include "device/threadeddevicesession.h"
#include "workflow/workflowcontroller.h"
#include "app/ui/windows/progresswindow.h"
#include "app/core/activate.h"
#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/theme.h"
#include "app/ui/trend/trendwindow.h"
#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/services/tempcompchartservice.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/polling/pollenginecontroller.h"
#include "app/presentation/controllers/primarysettingscoordinator.h"
#include "app/presentation/controllers/rangeoperationdispatcher.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/controllers/tabflowcoordinator.h"
#include "app/presentation/controllers/contextmenu/workmenucontroller.h"
#include "app/presentation/controllers/contextmenu/calibrationmenucontroller.h"
#include "app/presentation/controllers/headerdragselectioncontroller.h"
#include "app/presentation/presenters/settings/settingspresenter.h"
#include "app/presentation/presenters/polling/pollpresenter.h"
#include "app/presentation/presenters/writeoperationspresenter.h"
#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"
#include "app/presentation/presenters/operationqueuepresenter.h"
#include "app/presentation/presenters/resetpresenter.h"
#include "app/presentation/presenters/polling/pollviewpresenter.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"
#include "app/presentation/presenters/settings/settingsreadpresenter.h"
#include "app/presentation/presenters/settings/settingswritepresenter.h"
#include "app/presentation/presenters/settings/settingsvalidationpresenter.h"
#include "app/presentation/presenters/polling/pollheaderpresenter.h"
#include "app/presentation/models/deviceuistate.h"

enum GasType                    { Methane, CarbonMonoxide };
enum GasMixTable                { GasMix1 = 0, GasMix2, GasMix3 };
enum Tabs                       { settingsTab = 0, workModeTab, calibrationTab };
template <class T>
struct TableItem {
    QTableWidgetItem* item;
    T value;
    bool ok;
};

template <class T>
struct Range
{
private:
    T _min;
    T _max;
public:
    Range(T min, T max) : _min(min), _max(max) { }
    bool Contains(T value) const
    {
        return (value >= _min && value <= _max);
    }
};

namespace Ui {
class MainWindow;
}
class QCloseEvent;

namespace app::ui
{
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    std::unique_ptr<app::core::Settings> mySettings;
    int currentGasMix = GasMixTable::GasMix1;
    QLabel* statusQueryLabel;
    QLabel* statusResponseLabel;
    QLabel* statusPortLabel;
    QWidget* statusIoWidget = nullptr;
    app::core::LedIndicator* statusRxIndicator = nullptr;
    app::core::LedIndicator* statusTxIndicator = nullptr;
    QTimer* statusIoBlinkTimer = nullptr;
    qint64 statusRxLastActivityMs = 0;
    qint64 statusTxLastActivityMs = 0;
    bool statusIoBlinkPhase = false;
    QLabel* currentGasMixLabel = nullptr;
    QTableWidget* primarySettingsUnifiedTable = nullptr;
    QWidget* primaryReadOverlay = nullptr;
    QLabel* primaryReadOverlayLabel = nullptr;
    QTimer* primaryReadOverlayTimer = nullptr;
    QSpinBox* primaryAddrSpin = nullptr;
    QSpinBox* primarySerialSpin = nullptr;
    QComboBox* primaryClassCombo = nullptr;
    QComboBox* primarySensorCombo = nullptr;
    QComboBox* primaryValveCombo = nullptr;
    QWidget* addressControlPanel = nullptr;
    QStackedWidget* addressControlStack = nullptr;
    QLabel* addressControlSettingsLabel = nullptr;
    QLabel* addressControlPollLabel = nullptr;
    QSpinBox* addressControlSettingsSpin = nullptr;
    QSpinBox* addressControlPollSpin = nullptr;
    QLabel* addressControlRangeLabel = nullptr;
    QPushButton* addressControlLeftButton = nullptr;
    QPushButton* addressControlRightButton = nullptr;
    bool addressControlSyncInProgress = false;
    int settingsAddressCurrent = 0;
    int pollBaseAddressCurrent = 1;
    int pollDeviceCountCurrent = 12;
    QString primaryVersionText = "n/a";
    bool primarySettingsSyncInProgress = false;
    bool primarySpinPairSyncInProgress = false;
    int primaryAddrSpinLastValue = 0;
    int primarySerialSpinLastValue = 0;
    bool primaryAddrSpinSyncArmed = false;
    bool primarySerialSpinSyncArmed = false;
    QShortcut* keyCtrlTab;
    QTimer* pollTimer = nullptr;
    app::ui::controllers::PollCadenceController pollCadenceController;
    app::ui::controllers::OperationQueueController operationQueue;
    app::ui::controllers::PollEngineController pollEngineController;
    app::ui::controllers::PrimarySettingsCoordinator primarySettingsCoordinator;
    app::ui::controllers::RangeOperationDispatcher rangeOperationDispatcher;
    app::ui::controllers::WorkMenuController workMenuController;
    app::ui::controllers::CalibrationMenuController calibrationMenuController;
    app::ui::controllers::HeaderDragSelectionController headerDragSelectionController;
    app::ui::services::TempCompChartService tempCompChartService;
    app::ui::controllers::TabFlowCoordinator tabFlowCoordinator;
    app::features::primarysettings::PrimarySettingsFeature primarySettingsFeature;
    app::ui::presenters::SettingsPresenter settingsPresenter;
    app::ui::presenters::PollPresenter pollPresenter;
    app::ui::presenters::WriteOperationsPresenter writeOperationsPresenter;
    app::ui::presenters::CalibrationWritePresenter calibrationWritePresenter;
    app::ui::presenters::OperationQueuePresenter operationQueuePresenter;
    app::ui::controllers::StatusBarCoordinator statusBarCoordinator;
    app::ui::presenters::ResetPresenter resetPresenter;
    app::ui::presenters::PollViewPresenter pollViewPresenter;
    app::ui::presenters::PollRowStylePresenter pollRowStylePresenter;
    app::ui::presenters::PollHeaderPresenter pollHeaderPresenter;
    QVector<int> excluded;
    QVector<bool> noReplyRows;
    app::core::PollingProbeScheduler pollingProbeScheduler;
    bool calibTableOk = false;
    bool settingsTableOk = false;
    bool tempCompTableOk = true;
    bool writeTempCompAfterPrimary = false;
    QWidget* settTab;
    QWidget* workTab;
    QWidget* calibTab;
    std::unique_ptr<device::DeviceBackend> deviceBackend;
    std::vector<std::unique_ptr<device::IDeviceSession>> sgitemArr;
    app::workflow::WorkflowController workflow;
    domain::PrimarySettings newSettings;
    domain::TempComp newTCompSettings;
    app::features::devicewindows::DeviceWindowsFeature deviceWindowsFeature;
    QVector<int> calibrationTargetRowsInProgress;

    void readSettingsFile();
    void setGasMixTableItem(int type, int indexColumn, const QString& value);
    void setItemColor(QTableWidgetItem* item, QColor color);
    bool verifyMethaneTable();
    bool verifyCarbonMonoxideTable();
    template<typename T>
    std::unique_ptr<std::vector<TableItem<T>>> getTableItems(QTableWidget* table, int row = 0);
    void initHotkeys();
    bool verifySettingsTab();
    void initUI();
    void setupAddressControlPanel();
    void refreshAddressControlPanel();
    int activePollDeviceCount() const;
    void applyPolledDeviceCountToTables();
    void applyPollingRowVisibility();
    void toggleHideExcludedRowsInTables();
    void resetTableVHeader(QTableWidget* table, bool clear = false);
    void setEnabledGasMixAllButton(int gasMix, bool enable);
    void resetWriteCalibAllState();
    void handleWriteTempDataMode(int addr);
    void handleWriteCalibMode();
    void handleWriteCalibAllMode(int addr);
    void handleSettingsTabWrite(int uiOperationId);
    void handleCalibrationTabWrite(int uiOperationId);
    QString primarySettingsValueAt(int row) const;
    void finalizePrimarySettingsRead();
    void refreshSettingsWriteAvailability();
    bool prepareSingleDeviceWrite(bool requireExclusiveWindow);
    std::vector<numeric::fixed> gasMixValuesForSensor(int sensorType);
    app::ui::presenters::WriteOperationsPresenter::SingleDeviceWriteContext
    makeSingleDeviceWriteContext();
    void handleResetDeviceMode(int baseAddr);
    void handlePollingDataSuccess(int tabIndex,
                                  int baseAddr,
                                  QTableWidget* table,
                                  int index,
                                  const domain::SgitemData& data,
                                  const device::DeviceCapabilities& caps,
                                  bool deprecatedProtocol);
    void handlePollingNoReply(int baseAddr, QTableWidget* table, int index);
    void handlePollingAfterResponse(int tabIndex, int index);
    void handleRangeOperationMode(int addr);
    app::ui::presenters::PollRowStylePresenter::RedrawContext makePollingRowStyleContext(
        QTableWidget* table);
    void redrawPollingTableForTab(int tabIndex);
    void redrawPollingRows(QTableWidget* table);
    void redrawAllPollingTables();
    app::ui::controllers::PollEngineController::SettingsContext makeSettingsTickContext(
        bool portOpen, bool settingsTabActive, int index, int addr);
    app::ui::controllers::PollEngineController::RangeContext makeInactiveRangeTickContext(bool portOpen);
    app::ui::controllers::PollEngineController::RangeContext makeActiveRangeTickContext(
        bool portOpen, int tabIndex);
    void handleResetCalibrationMode();
    void handleResetCountersMode();
    void handleResetLifetimeMode();
    void handleWaitWriteOkMode();
    void handleResetAllDevicesMode();
    void openTrendWindowForRow(int row);
    std::optional<int> resolveTableRowFromContextMenuPos(QTableWidget* table, const QPoint& pos) const;
    void showWorkContextMenuForRow(int row, QTableWidget* table, const QPoint& pos);
    void showCalibrationContextMenuForRow(int row, QTableWidget* table, const QPoint& pos);
    void appendTrendSample(int absoluteAddr, const domain::SgitemData& data);
    void disconnectSessionForReset(int index);
    void disconnectAllSessionsForReset();
    void setResponseOk();
    void setResponseNoReply();
    void setResponseNA();
    void pulseStatusRx();
    void pulseStatusTx();
    void updateStatusIoIndicators(bool advanceBlinkPhase = true);
    void setOperationPendingStatus(const QString& text);
    void setPollingExchangePendingStatus(int absoluteAddr, const QString& phase);
    void setPollingExchangeResultStatus(int absoluteAddr, bool success);
    void setPollingIdleStatus();
    void refreshPollingExchangeStatus(bool force);
    void resetPollingStats();
    void setupPrimarySettingsTabLayout();
    void setupWorkModeTabLayout();
    void setupCalibrationTabLayout();
    void applyTableTypography();
    void buildPrimarySettingsUnifiedTable();
    app::ui::presenters::SettingsReadPresenter::Context makePrimarySettingsReadContext(
        bool disableTempComp) const;
    app::ui::presenters::SettingsWritePresenter::Context makePrimarySettingsWriteContext(
        const std::function<QString(int)>& textAtRow) const;
    app::ui::presenters::SettingsValidationPresenter::Context
    makePrimarySettingsValidationContext(
        const std::function<QString(int)>& textAtRow,
        const std::function<void(int, const QColor&)>& setRowColor) const;
    void applyPrimarySettingsReadResult(
        const app::ui::presenters::SettingsReadPresenter::Result& result);
    void applyPrimarySensorVisuals();
    void syncPrimarySettingsUnifiedFromLegacy();
    void syncPrimarySettingsLegacyFromUnified(int row);
    void syncPrimarySettingsLegacyForVerification();
    void ensurePrimaryReadOverlay();
    void updatePrimaryReadOverlayGeometry();
    void updatePrimaryReadOverlayText();
    void setPrimaryReadInProgress(bool active);
    void syncExcludedRowInteractivity();
    void setRowExcluded(int row, bool exclude);
    bool hasAnyPolledConnectedDevice();
    bool isCalibrationEligibleRow(int row);
    void refreshActionButtonsState();
    void updateCalibrateSelectedActionState();
    void applyCalibrationSelectionHeaderHighlight();
    QString gasMixLabel(int gasMix) const;
    domain::DeviceState sessionStateAt(int index);
    void sessionConnectAt(int index, int absoluteAddr);
    void sessionRequestDataAt(int index);
    std::unique_ptr<domain::SgitemData> sessionResultAt(int index);
    device::DeviceCapabilities sessionCapabilitiesAt(int index);
    bool sessionIsDeprecatedProtocolAt(int index);
    void setNoReplyRowFlag(int row, bool noReply);
    app::ui::models::DeviceUiState currentRowVisualState(int row) const;
    bool pollingRowHasVisibleData(int row) const;
    void markPollingRowsStaleForActiveRange();
    void markPollingRowStale(int row);
    void clearPollingRowStale(int row);
    void clearAllPollingRowsStale();
    void preservePollingVisualState(int row);
    void preservePollingVisualStateForActiveRange();
    void clearPreservedPollingVisualState(int row);
    void clearAllPreservedPollingVisualState();
    void ensureSignalColumn();
    int signalColumnForTable(const QTableWidget* table) const;
    void recordPollRequestIssued(int absoluteAddr);
    void recordPollSuccess(int absoluteAddr);
    void recordPollError(int absoluteAddr);
    void updateSignalCell(QTableWidget* table, int row, int absoluteAddr);
    void refreshSignalTooltipsForCurrentRange();
    void refreshVisibleSignalTooltipAtCursor();
    void refreshSignalCellsForCurrentRange(bool preserveExcluded = false);
    void resetSignalStats();
    void applySignalStatsSettings();
    void consumeDeferredPollingAddr(int absoluteAddr);
    void markPollingAddrNoReply(int absoluteAddr);
    void markPollingAddrSuccess(int absoluteAddr);
    bool shouldDeferPollingAddrInRange(int absoluteAddr, int baseAddr, int activeDeviceCount);
    void onPollingAddrScheduled(int absoluteAddr);
    void resetPollingPriorityForNonPolledAddrs(int baseAddr, int activeDeviceCount);
    void updateCurrentGasMixLabel(int gasMix);
    void showActionResultToast(const QString& text, bool success);
    void showTempCompChartForRow(int row);
    bool isBusIdle();
    bool ensureExclusiveWriteWindow(int targetIndex);
    void releaseExclusiveWriteWindow();
    std::optional<int> activePollingRowForAbsoluteAddr(int absoluteAddr) const;
    bool isAbsoluteAddrInActivePollRange(int absoluteAddr) const;
    void syncOpenSystemInfoWindowsForActiveRange();
    void openSystemInfoWindowForRow(int row);
    void updateOpenSystemInfoWindow(int absoluteAddr,
                                    const domain::SgitemData& data,
                                    const device::DeviceCapabilities& caps,
                                    const QString& protocolName);
    void clearOpenSystemInfoWindow(int absoluteAddr);
    void handleSystemInfoContextAction(int requestedAbsoluteAddr,
                                       app::ui::systeminfo::SystemInfoWindow::ContextAction action,
                                       QWidget* dialogParent);
    void tryAutoReconnectPort();
    void processBroadcastResetProgress();
    void schedulePollingResumeDelay();
    void tryReadPrimarySettingsWithRetry(int requestId, int targetAddr, int attemptsLeft);
    void cancelPrimaryReadRequest();
    int allocateUiOperationId();
    void emitVerifyDataForCurrentOperation(bool success);
    void emitDataSentForCurrentOperation(const QString& text, bool success);
    void emitEndDataSendingForCurrentOperation();
    void enqueueOperation(app::workflow::Mode mode,
                          std::optional<uint32_t> deviceAddr = std::nullopt,
                          int uiOperationId = 0);

signals:
    void verifyData(int operationId, bool success);
    void dataSent(int operationId, QString text, bool success);
    void endDataSending(int operationId);

private slots:
    void aboutButton();
    void verifyTempCompTab();
    void calibrateAll();
    void settingsButton();
    void startButton();
    void licenseButton();
    void defaultButton();
    void typeGasDetector();
    void gasMixRadioButtons();
    void verifyCalibrationTab();
    void nextTab();
    void settingsTabChanged();
    void readSettingsButton();
    void timerOverflow();
    void addrSpinChanged(int value);
    void addrSpinChanged2(int value);
    void writeButton();
    void tabChanged(int index);
    void tempCorrButton();
    void workTableMenu(QPoint pos);
    void calibrationTableMenu(QPoint pos);
    void resetDeviceMenu(uint addr);
    void resetCalibrationMenu(uint addr);
    void registered();
    void resetAllDevicesButton();
    void togglePollRow(int row);
    void workOrCalibTableDoubleClicked(int row, int column);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    int lastTabIndex = Tabs::settingsTab;
    int autoReconnectTicksLeft = 0;
    bool exclusiveWriteWindowActive = false;
    int exclusiveWriteWindowTarget = -1;
    bool hideExcludedRowsInTables = false;
    int pollingStatusCurrentAddr = -1;
    int pollingStatusSuccessCount = 0;
    int pollingStatusErrCount = 0;
    qint64 pollingStatusLastUiUpdateMs = 0;
    qint64 pollingStatsStartedMs = 0;
    QVector<qint64> pollingSuccessTimestampsMs;
    app::core::PollSignalStats pollSignalStats;
    bool pollingStatusActive = false;
    int primaryReadRequestSeq = 0;
    int primaryReadOverlayFrame = 0;
    QString primaryReadButtonText;
    bool primaryReadInProgress = false;
    bool primaryReadIoIssued = false;
    int nextUiOperationId = 1;
    bool broadcastResetInProgress = false;
    bool broadcastResetPollTimerWasActive = false;
    qint64 broadcastResetIdleDeadlineMs = 0;
    qint64 broadcastResetResumeAtMs = 0;
    qint64 resetPollingResumeAtMs = 0;
    bool pollingTabEntryWarmupInProgress = false;
    qint64 pollingTabEntryIdleDeadlineMs = 0;
    qint64 signalTooltipLastRefreshMs = 0;
    int broadcastResetActiveDeviceCount = 0;
    QVector<bool> stalePollingRows;
    QVector<bool> preservedPollingRowVisuals;
    QVector<app::ui::models::DeviceUiState> preservedPollingRowStates;
};
} // namespace app::ui

#endif // MAINWINDOW_H









