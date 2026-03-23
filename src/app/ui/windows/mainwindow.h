#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include <QMainWindow>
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
#include "app/ui/windows/addresscontrolpanel.h"
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/operationqueuepresenter.h"

enum GasMixTable                { GasMix1 = 0, GasMix2, GasMix3 };
enum Tabs                       { settingsTab = 0, workModeTab, calibrationTab };
class QTableWidgetItem;
template <class T>
struct TableItem {
    QTableWidgetItem* item;
    T value;
    bool ok;
};

namespace Ui {
class MainWindow;
}
class QCloseEvent;
class QComboBox;
class QEvent;
class QLabel;
class QObject;
class QPoint;
class QShortcut;
class QTableWidget;
class QTimer;
class QWidget;

namespace app::core
{
class Settings;
class Activate;
}

namespace app::orchestration
{
class PollingResponseOrchestrator;
class PollingTableOrchestrator;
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
    std::unique_ptr<app::orchestration::PollingResponseOrchestrator> pollingResponseOrchestrator_;
    std::unique_ptr<app::orchestration::PollingTableOrchestrator> pollingTableOrchestrator_;
    void loadAppSettings();
    template<typename T>
    std::unique_ptr<std::vector<TableItem<T>>> getTableItems(QTableWidget* table, int row = 0);
    void initializeHotkeys();
    bool validatePrimarySettingsTab();
    void initializeWindowUi();
    void initializeAddressControlPanel();
    void updateAddressControlPanel();
    int activePollDeviceCount() const;
    void applyPolledDeviceCountToTables();
    void applyPollingRowVisibility();
    void toggleHideExcludedRowsInTables();
    void resetTableVHeader(QTableWidget* table, bool clear = false);
    void setEnabledGasMixAllButton(int gasMix, bool enable);
    void handleSettingsTabWrite(int uiOperationId);
    void handleCalibrationTabWrite(int uiOperationId);
    QString primarySettingsValueAt(int row) const;
    void finalizePrimarySettingsRead();
    void refreshSettingsWriteAvailability();
    void startResetDeviceOperation(int baseAddr);
    void refreshCalibrationSelection();
    void verifyCalibrationTables();
    void cachePollingRowState(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol);
    void restorePollingRowsForCurrentRange();
    void tickRangeWriteOperation(int addr);
    app::features::RangeWriteFeature::Context buildRangeWriteContext(int addr);
    void redrawPollingTableForTab(int tabIndex);
    void redrawPollingRows(QTableWidget* table);
    void redrawAllPollingTables();
    void startResetAllDevicesOperation();
    void disconnectSessionForReset(int index);
    void disconnectPollingSessions();
    void disconnectAllSessionsForReset();
    void setupPrimarySettingsTabLayout();
    void setupWorkModeTabLayout();
    void setupCalibrationTabLayout();
    void applyTableTypography();
    void buildPrimarySettingsUnifiedTable();
    void applyPrimarySensorVisuals();
    void syncPrimarySettingsUnifiedFromLegacy();
    void syncPrimarySettingsLegacyFromUnified(int row);
    void syncPrimarySettingsLegacyForVerification();
    void ensurePrimaryReadOverlay();
    void updatePrimaryReadOverlayGeometry();
    void updatePrimaryReadOverlayText();
    void setPrimaryReadInProgress(bool active);
    void syncExcludedRowInteractivity();
    void setPollingRowExcluded(int row, bool exclude);
    bool hasAnyConnectedPolledDevice();
    bool canCalibratePollingRow(int row);
    void refreshActionButtonsState();
    void updateCalibrateSelectedActionState();
    void applyCalibrationSelectionHeaderHighlight();
    domain::DeviceState sessionStateAt(int index);
    void sessionConnectAt(int index, int absoluteAddr);
    void sessionRequestDataAt(int index);
    std::unique_ptr<protocol::model::SgitemData> sessionResultAt(int index);
    device::DeviceCapabilities sessionCapabilitiesAt(int index);
    bool sessionIsDeprecatedProtocolAt(int index);
    void refreshSignalCellsForCurrentRange(bool preserveExcluded = false);
    void applySignalStatsSettings();
    void showActionResultToast(const QString& text, bool success);
    void showTempCompChartForRow(int row);
    bool isBusIdle();
    bool ensureExclusiveWriteWindow(int targetIndex);
    void releaseExclusiveWriteWindow();
    std::optional<int> activePollingRowForAbsoluteAddr(int absoluteAddr) const;
    bool isAbsoluteAddrInActivePollRange(int absoluteAddr) const;
    app::features::PortLifecycleFeature::Context makePortLifecycleContext(bool startRequested);
    app::features::AppShutdownFeature::Context makeAppShutdownContext();
    void tryAutoReconnectPort();
    void cancelPrimaryReadRequest();
    void emitVerifyDataForCurrentOperation(bool success);
    void emitDataSentForCurrentOperation(const QString& text, bool success);
    void emitEndDataSendingForCurrentOperation();

signals:
    void verifyData(int operationId, bool success);
    void dataSent(int operationId, QString text, bool success);
    void endDataSending(int operationId);

private slots:
    void openAboutWindow();
    void validateTempCompTab();
    void startCalibration();
    void openSettingsWindow();
    void togglePortConnection();
    void openActivationWindow();
    void applyDefaultLifeCounter();
    void applySensorTypeDefaults();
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
    void closeEvent(QCloseEvent* event) override;

private:
    int lastTabIndex_ = Tabs::settingsTab;
    bool exclusiveWriteWindowActive_ = false;
    int exclusiveWriteWindowTarget_ = -1;
};
} // namespace app::ui

#endif // MAINWINDOW_H













