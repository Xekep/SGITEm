#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <QMainWindow>
#include <QRect>
#include <QString>
#include <QVector>
#include "app/orchestration/calibrationorchestrator.h"
#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/operationorchestrator.h"
#include "app/orchestration/primarysettingsorchestrator.h"
#include "app/orchestration/pollingorchestrator.h"
#include "domain/sgitem.h"
#include "device/protocolinfo.h"
#include "app/features/activationuifeature.h"
#include "app/features/appshutdownfeature.h"
#include "app/features/mainwindowbootstrapfeature.h"
#include "app/features/polldriverfeature.h"
#include "app/features/portlifecyclefeature.h"
#include "app/presentation/controllers/workmodestopwatchcontroller.h"
#include "app/ui/windows/addresscontrolpanel.h"
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/operationqueuepresenter.h"

enum GasMixTable                { GasMix1 = 0, GasMix2, GasMix3 };
enum Tabs                       { settingsTab = 0, workModeTab, calibrationTab };
namespace Ui {
class MainWindow;
}
class QCloseEvent;
class QComboBox;
class QEvent;
class QHeaderView;
class QLabel;
class QMoveEvent;
class QObject;
class QPoint;
class QResizeEvent;
class QShortcut;
class QTableWidget;
class QTimer;
class QToolButton;
class QWidget;

namespace app::core
{
class Settings;
class Activate;
}

namespace app::ui::tabs
{
class PrimarySettingsTab;
class CalibrationTab;
class WorkModeTab;
}

namespace app::ui
{
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(app::core::Activate& activate, QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui_;
    app::core::Activate& activate_;
    std::unique_ptr<app::core::Settings> appSettings_;
    app::ui::AddressControlPanel addressControlPanel_;
    int settingsAddressCurrent_ = 0;
    int pollBaseAddressCurrent_ = 1;
    int pollDeviceCountCurrent_ = 12;
    QShortcut* nextTabShortcut_;
    QTimer* pollTimer_ = nullptr;
    app::presentation::controllers::OperationQueueController operationQueue_;
    app::orchestration::CalibrationOrchestrator calibrationOrchestrator_;
    app::orchestration::OperationOrchestrator operationOrchestrator_;
    app::orchestration::PollingOrchestrator pollingOrchestrator_;
    app::orchestration::PrimarySettingsOrchestrator primarySettingsOrchestrator_;
    app::features::ActivationUiFeature activationUiFeature_;
    app::features::AppShutdownFeature appShutdownFeature_;
    app::features::MainWindowBootstrapFeature mainWindowBootstrapFeature_;
    app::features::PollDriverFeature pollDriverFeature_;
    app::features::PortLifecycleFeature portLifecycleFeature_;
    app::presentation::presenters::OperationQueuePresenter operationQueuePresenter_;
    app::presentation::controllers::StatusBarCoordinator statusBarCoordinator_;
    QVector<int> excludedRows_;
    QVector<int> excludedAbsoluteAddrs_;
    bool isPrimarySettingsTableValid_ = false;
    bool isTempCompTableValid_ = true;
    bool shouldWriteTempCompAfterPrimary_ = false;
    QWidget* settingsTabPage_;
    QWidget* workModeTabPage_;
    QWidget* calibrationTabPage_;
    app::orchestration::DeviceSessionManager deviceSessionManager_;
    app::workflow::WorkflowController workflow_;
    domain::PrimarySettings pendingPrimarySettings_;
    domain::TempComp pendingTempCompSettings_;
    std::unique_ptr<app::ui::tabs::PrimarySettingsTab> primarySettingsTab_;
    std::unique_ptr<app::ui::tabs::CalibrationTab> calibrationTab_;
    std::unique_ptr<app::ui::tabs::WorkModeTab> workModeTab_;
    void loadAppSettings();
    void initializeHotkeys();
    void initializeUiConnections();
    void bindPollingTableSignals(QTableWidget* table, void (MainWindow::*contextMenuSlot)(QPoint));
    void initializeWindowUi();
    void applyUtf8FormTexts();
    void initializeAddressControlPanel();
    void updateAddressControlPanel();
    int activePollDeviceCount() const;
    void applyPolledDeviceCountToTables();
    void applyPollingRowVisibility();
    void toggleHideExcludedRowsInTables();
    void resetTableVHeader(QTableWidget* table, bool clear = false);
    void handleSettingsTabWrite(int uiOperationId);
    void handleCalibrationTabWrite(int uiOperationId, int row);
    QString primarySettingsValueAt(int row) const;
    void refreshSettingsWriteAvailability();
    void refreshCalibrationSelection();
    void cachePollingRowState(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol);
    void restorePollingRowsForCurrentRange();
    void tickRangeWriteOperation(int baseAddr);
    void redrawPollingTableForTab(int tabIndex);
    void redrawPollingRows(QTableWidget* table);
    void redrawAllPollingTables();
    void setupPrimarySettingsTabLayout();
    void setupWorkModeTabLayout();
    void setupCalibrationTabLayout();
    void applyTableTypography();
    void syncExcludedRowInteractivity();
    void setPollingRowExcluded(int row, bool exclude);
    void rebuildVisibleExcludedRows();
    bool hasAnyConnectedPolledDevice();
    bool canCalibratePollingRow(int row);
    void refreshActionButtonsState();
    void applyCalibrationSelectionHeaderHighlight();
    void refreshSignalCellsForCurrentRange(bool preserveExcluded = false);
    void applySignalStatsSettings();
    void showActionResultToast(const QString& text, bool success);
    void showTempCompChartForRow(int row);
    bool isBusIdle();
    bool shouldConfirmCloseWhilePolling() const;
    void setupWorkModeStopwatchHeaderIndicator();
    void toggleWorkModeStopwatch();
    void clearWorkModeStopwatch();
    void syncWorkModeStopwatchHeaderIndicator();
    QHeaderView* workModeTableHeader() const;
    bool shouldShowWorkModeStopwatchHeaderIndicator() const;
    bool isWorkModeStopwatchHeaderSection(const QPoint& pos) const;
    void setWorkModeStopwatchHeaderHover(bool hovered);
    bool handleWorkModeStopwatchHeaderEvent(QObject* watched, QEvent* event);
    bool handlePollingHeaderBulkExcludeEvent(QObject* watched, QEvent* event);
    QRect workModeStopwatchHeaderIndicatorRect() const;
    void updateWorkModeStopwatchHeaderIndicatorGeometry();
    void refreshWorkModeStopwatchColumn(bool force = false);
    int excludeDisconnectedPollingRows();
    std::optional<int> activePollingRowForAbsoluteAddr(int absoluteAddr) const;
    bool isAbsoluteAddrInActivePollRange(int absoluteAddr) const;
    app::features::PortLifecycleFeature::Context makePortLifecycleContext(bool startRequested);
    app::features::AppShutdownFeature::Context makeAppShutdownContext();
    void tryAutoReconnectPort();
    void cancelPrimaryReadRequest();
    void emitVerifyDataForCurrentOperation(bool success);
    void emitDataSentForCurrentOperation(const QString& text, bool success);
    void emitEndDataSendingForCurrentOperation();
    void markPollingRowStaleForWrite(int row);
    bool isSensorResourceWritable() const;
    void refreshSensorResourceWriteState();
    void syncCalibrationResourceColumnVisibility();
    bool handleCalibrationHeaderCtrlSelection(QObject* watched, QEvent* event);
    void applyVerticalMaximize();
    void restoreVerticalMaximize();

signals:
    void verifyData(int operationId, bool success);
    void dataSent(int operationId, QString text, bool success);
    void endDataSending(int operationId);

private slots:
    void openAboutWindow();
    void startCalibration();
    void openSettingsWindow();
    void togglePortConnection();
    void openActivationWindow();
    void applyDefaultSensorResource();
    void switchToNextTab();
    void refreshSettingsTabState();
    void startPrimarySettingsRead();
    void timerOverflow();
    void onPollBaseAddressChanged(int value);
    void onSettingsAddressChanged(int value);
    void startWriteOperation();
    void tabChanged(int index);
    void startTemperatureCorrection();
    void showWorkTableContextMenu(QPoint pos);
    void showCalibrationTableContextMenu(QPoint pos);
    void showResetDeviceMenu(uint addr);
    void showResetCalibrationMenu(uint addr);
    void applyRegisteredUiState();
    void resetAllDevices();
    void togglePollingRowInclusion(int row);
    void openTrendWindowForPollingRow(int row, int column);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    int lastTabIndex_ = Tabs::settingsTab;
    QRect verticalMaximizeRestoreGeometry_;
    bool verticalMaximized_ = false;
    bool handlingVerticalMaximize_ = false;
    bool calibrationHeaderCtrlSelectionActive_ = false;
    int calibrationHeaderCtrlStartRow_ = -1;
    int calibrationHeaderCtrlEndRow_ = -1;
    bool calibrationHeaderCtrlAppliedRange_ = false;
    bool calibrationHeaderCtrlSelectRange_ = true;
    std::unordered_map<int, bool> calibrationHeaderCtrlOriginalSelection_;
    QToolButton* workModeStopwatchHeaderIndicator_ = nullptr;
    bool workModeStopwatchHeaderPressArmed_ = false;
    app::presentation::controllers::WorkModeStopwatchController workModeStopwatchController_;
};
} // namespace app::ui

#endif // MAINWINDOW_H


