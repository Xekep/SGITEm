#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <functional>
#include <memory>
#include <optional>
#include <QMainWindow>
#include <QString>
#include <QVector>
#include "app/orchestration/calibrationorchestrator.h"
#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/operationorchestrator.h"
#include "app/orchestration/pollingdeviceactions.h"
#include "app/orchestration/pollingnavigation.h"
#include "app/orchestration/primarysettingsorchestrator.h"
#include "app/orchestration/pollingorchestrator.h"
#include "domain/sgitem.h"
#include "device/protocolinfo.h"
#include "app/features/activationuifeature.h"
#include "app/features/appshutdownfeature.h"
#include "app/features/mainwindowbootstrapfeature.h"
#include "app/features/polldriverfeature.h"
#include "app/features/portlifecyclefeature.h"
#include "app/presentation/controllers/primarysettingscontroller.h"
#include "app/presentation/presenters/portcontrolspresenter.h"
#include "app/ui/windows/addresscontrolpanel.h"
#include "app/ui/windows/primarysettingstab.h"
#include "app/ui/windowchrome.h"
#include "workflow/workflowcontroller.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"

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
    QShortcut* nextTabShortcut_;
    QTimer* pollTimer_ = nullptr;
    app::presentation::controllers::OperationQueueController operationQueue_;
    app::orchestration::DeviceSessionManager deviceSessionManager_;
    app::workflow::WorkflowController workflow_;
    app::orchestration::CalibrationOrchestrator calibrationOrchestrator_;
    app::orchestration::OperationOrchestrator operationOrchestrator_;
    app::orchestration::PollingDeviceActions pollingDeviceActions_;
    app::orchestration::PollingOrchestrator pollingOrchestrator_{pollingDeviceActions_.Views()};
    app::orchestration::PollingNavigation pollingNavigation_{pollingOrchestrator_.Visuals(), pollingOrchestrator_.Signals()};
    app::ui::tabs::PrimarySettingsTab primarySettingsTab_{ui_};
    app::presentation::settings::PrimarySettingsController primarySettingsForm_{activate_, primarySettingsTab_};
    app::orchestration::PrimarySettingsOrchestrator primarySettingsOrchestrator_;
    app::features::ActivationUiFeature activationUiFeature_;
    app::features::AppShutdownFeature appShutdownFeature_;
    app::features::MainWindowBootstrapFeature mainWindowBootstrapFeature_;
    app::features::PollDriverFeature pollDriverFeature_;
    app::features::PortLifecycleFeature portLifecycleFeature_;
    app::presentation::controllers::StatusBarCoordinator statusBarCoordinator_;
    std::optional<app::presentation::presenters::PortControlsPresenter> portControls_;
    bool isTempCompTableValid_ = true;
    QWidget* settingsTabPage_;
    QWidget* workModeTabPage_;
    QWidget* calibrationTabPage_;
    std::unique_ptr<app::ui::tabs::CalibrationTab> calibrationTab_;
    std::unique_ptr<app::ui::tabs::WorkModeTab> workModeTab_;
    void loadAppSettings();
    void initializeHotkeys();
    void initializeUiConnections();
    void bindDeviceOperations(int initialPollingTab);
    void bindPollingTableSignals(QTableWidget* table, void (MainWindow::*contextMenuSlot)(QPoint));
    void initializeWindowUi();
    void applyUtf8FormTexts();
    void initializeAddressControlPanel();
    void updateAddressControlPanel();
    int activePollDeviceCount() const;
    void refreshSettingsWriteAvailability();
    void refreshCalibrationSelection();
    void setupPrimarySettingsTabLayout();
    void setupWorkModeTabLayout();
    void setupCalibrationTabLayout();
    void applyTableTypography();
    bool hasAnyConnectedPolledDevice();
    bool canCalibratePollingRow(int row);
    void refreshActionButtonsState();
    void validateCalibrationTables();
    app::orchestration::CalibrationOrchestrator::CalibrationBatchPlan calibrationPlan();
    void applySignalStatsSettings();
    void showActionResultToast(const QString& text, bool success);
    void showTempCompChartForRow(int row);
    bool shouldConfirmCloseWhilePolling() const;
    void refreshWorkModeStopwatchColumn(bool force = false);
    app::features::AppShutdownFeature::Context makeAppShutdownContext();
    void markPollingRowStaleForWrite(int row);
    void queueRangeWrite(app::workflow::Mode mode, app::workflow::RangeSessionTarget target);
    bool isSensorResourceWritable() const;
    void refreshSensorResourceWriteState();
    void syncCalibrationResourceColumnVisibility();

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
    void onSettingsAddressChanged(int value);
    void startPrimarySettingsWrite();
    void tabChanged(int index);
    void startTemperatureCorrection();
    void showWorkTableContextMenu(QPoint pos);
    void startSensorDiscovery();
    void showCalibrationTableContextMenu(QPoint pos);
    void showResetDeviceMenu(uint addr);
    void showResetCalibrationMenu(uint addr);
    void applyRegisteredUiState();
    void resetAllDevices();
    void openTrendWindowForPollingRow(int row, int column);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    app::ui::windowchrome::VerticalMaximizeController verticalMaximize_;
};
} // namespace app::ui

#endif // MAINWINDOW_H


