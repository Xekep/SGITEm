#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include <QColor>
#include <QMainWindow>
#include <QString>
#include <QVector>
#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/primarysettingsorchestrator.h"
#include "app/orchestration/pollingorchestrator.h"
#include "domain/sgitem.h"
#include "device/protocolinfo.h"
#include "app/features/activationuifeature.h"
#include "app/features/appshutdownfeature.h"
#include "app/features/devicewindows/devicewindowsfeature.h"
#include "app/features/mainwindowbootstrapfeature.h"
#include "app/features/operationlaunchfeature.h"
#include "app/features/polldriverfeature.h"
#include "app/features/portlifecyclefeature.h"
#include "app/features/rangewritefeature.h"
#include "app/ui/windows/addresscontrolpanel.h"
#include "workflow/workflowcontroller.h"
#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/services/tempcompchartservice.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/controllers/tabflowcoordinator.h"
#include "app/presentation/controllers/contextmenu/workmenucontroller.h"
#include "app/presentation/controllers/contextmenu/calibrationmenucontroller.h"
#include "app/presentation/controllers/headerdragselectioncontroller.h"
#include "app/presentation/presenters/writeoperationspresenter.h"
#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"
#include "app/presentation/presenters/operationqueuepresenter.h"
#include "app/presentation/presenters/resetpresenter.h"

enum GasType                    { Methane, CarbonMonoxide };
enum GasMixTable                { GasMix1 = 0, GasMix2, GasMix3 };
enum Tabs                       { settingsTab = 0, workModeTab, calibrationTab };
class QTableWidgetItem;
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
class QColor;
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
    struct CachedTableRowState
    {
        bool valid = false;
        std::vector<QString> texts;
        std::vector<QColor> backgrounds;
        QString headerText;
    };

    struct CachedPollingRowState
    {
        bool valid = false;
        bool noReply = false;
        bool deprecatedProtocol = false;
        CachedTableRowState work;
        CachedTableRowState calibration;
    };

    Ui::MainWindow *ui;
    app::core::Activate& activate;
    std::unique_ptr<app::core::Settings> mySettings;
    int currentGasMix = GasMixTable::GasMix1;
    QLabel* currentGasMixLabel = nullptr;
    app::ui::AddressControlPanel addressControlPanel;
    int settingsAddressCurrent = 0;
    int pollBaseAddressCurrent = 1;
    int pollDeviceCountCurrent = 12;
    QShortcut* keyCtrlTab;
    QTimer* pollTimer = nullptr;
    app::presentation::controllers::OperationQueueController operationQueue;
    app::presentation::controllers::WorkMenuController workMenuController;
    app::presentation::controllers::CalibrationMenuController calibrationMenuController;
    app::presentation::controllers::HeaderDragSelectionController headerDragSelectionController;
    app::ui::services::TempCompChartService tempCompChartService;
    app::presentation::controllers::TabFlowCoordinator tabFlowCoordinator;
    app::orchestration::PollingOrchestrator pollingOrchestrator_;
    app::orchestration::PrimarySettingsOrchestrator primarySettingsOrchestrator_;
    app::features::ActivationUiFeature activationUiFeature;
    app::features::AppShutdownFeature appShutdownFeature;
    app::features::MainWindowBootstrapFeature mainWindowBootstrapFeature;
    app::features::PollDriverFeature pollDriverFeature;
    app::features::PortLifecycleFeature portLifecycleFeature;
    app::features::OperationLaunchFeature operationLaunchFeature;
    app::features::RangeWriteFeature rangeWriteFeature;
    app::presentation::presenters::WriteOperationsPresenter writeOperationsPresenter;
    app::presentation::presenters::CalibrationWritePresenter calibrationWritePresenter;
    app::presentation::presenters::OperationQueuePresenter operationQueuePresenter;
    app::presentation::controllers::StatusBarCoordinator statusBarCoordinator;
    app::presentation::presenters::ResetPresenter resetPresenter;
    QVector<int> excluded;
    bool calibTableOk = false;
    bool settingsTableOk = false;
    bool tempCompTableOk = true;
    bool writeTempCompAfterPrimary = false;
    QWidget* settTab;
    QWidget* workTab;
    QWidget* calibTab;
    app::orchestration::DeviceSessionManager deviceSessionManager_;
    app::workflow::WorkflowController workflow;
    domain::PrimarySettings newSettings;
    domain::TempComp newTCompSettings;
    app::features::devicewindows::DeviceWindowsFeature deviceWindowsFeature;
    std::unique_ptr<app::ui::tabs::PrimarySettingsTab> primarySettingsTab_;
    std::unique_ptr<app::ui::tabs::CalibrationTab> calibrationTab_;
    std::unique_ptr<app::ui::tabs::WorkModeTab> workModeTab_;
    std::array<CachedPollingRowState, 248> pollingRowCache_;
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
    void handleSettingsTabWrite(int uiOperationId);
    void handleCalibrationTabWrite(int uiOperationId);
    QString primarySettingsValueAt(int row) const;
    void finalizePrimarySettingsRead();
    void refreshSettingsWriteAvailability();
    std::vector<numeric::fixed> gasMixValuesForSensor(int sensorType);
    void handleResetDeviceMode(int baseAddr);
    void handlePollingDataSuccess(int tabIndex,
                                  int baseAddr,
                                  QTableWidget* table,
                                  int index,
                                  const protocol::model::SgitemData& data,
                                  const device::DeviceCapabilities& caps,
                                  bool deprecatedProtocol);
    void handlePollingNoReply(int baseAddr, QTableWidget* table, int index);
    void handlePollingAfterResponse(int tabIndex, int index);
    void cachePollingRowState(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol);
    void restorePollingRowsForCurrentRange();
    void handleRangeOperationMode(int addr);
    app::features::RangeWriteFeature::Context makeRangeWriteContext(int addr);
    void redrawPollingTableForTab(int tabIndex);
    void redrawPollingRows(QTableWidget* table);
    void redrawAllPollingTables();
    void handleResetAllDevicesMode();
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
    std::unique_ptr<protocol::model::SgitemData> sessionResultAt(int index);
    device::DeviceCapabilities sessionCapabilitiesAt(int index);
    bool sessionIsDeprecatedProtocolAt(int index);
    void refreshSignalCellsForCurrentRange(bool preserveExcluded = false);
    void applySignalStatsSettings();
    void updateCurrentGasMixLabel(int gasMix);
    void showActionResultToast(const QString& text, bool success);
    void showTempCompChartForRow(int row);
    bool isBusIdle();
    bool ensureExclusiveWriteWindow(int targetIndex);
    void releaseExclusiveWriteWindow();
    std::optional<int> activePollingRowForAbsoluteAddr(int absoluteAddr) const;
    bool isAbsoluteAddrInActivePollRange(int absoluteAddr) const;
    void handleSystemInfoContextAction(int requestedAbsoluteAddr,
                                       app::ui::systeminfo::SystemInfoWindow::ContextAction action,
                                       QWidget* dialogParent);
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
    bool exclusiveWriteWindowActive = false;
    int exclusiveWriteWindowTarget = -1;
};
} // namespace app::ui

#endif // MAINWINDOW_H










