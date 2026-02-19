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
#include <QLayout>
#include <QToolTip>
#include <QDesktopServices>
#include <QModelIndex>
#include <QMessageBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QByteArray>
#include <QMap>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QComboBox>
#include <QSpinBox>
#include <QShortcut>
#include "app/ui/settingswindow.h"
#include "app/ui/activatewindow.h"
#include "app/core/settings.h"
#include "app/ui/loadingwindow.h"
#include "app/ui/aboutwindow.h"
#include "device/devicebackend.h"
#include "device/devicesession.h"
#include "device/threadeddevicesession.h"
#include "workflow/workflowcontroller.h"
#include "app/core/journal.h"
#include "app/ui/progresswindow.h"
#include "app/core/activate.h"
#include "app/ui/enteringkeycode.h"
#include "app/ui/theme.h"
#include "app/ui/trend/trendwindow.h"
#include "app/ui/systeminfo/systeminfowindow.h"
#include "app/ui/controllers/devicepollingcontroller.h"
#include "app/ui/controllers/operationqueuecontroller.h"
#include "app/ui/presenters/settingspresenter.h"
#include "app/ui/presenters/pollingpresenter.h"
#include "app/ui/presenters/writeoperationspresenter.h"
#include "app/ui/presenters/operationqueuepresenter.h"

enum GasType                    { Methane, CarbonMonoxide };
enum GasMixTable                { GasMix1 = 0, GasMix2, GasMix3 };
enum ThresoldTable              { Thresold1 = 0, Thresold2, Overload };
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
    bool IsRange(T value)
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
    QLabel* queryStatus;
    QLabel* responseStatus;
    QLabel* currPort;
    QLabel* currentGasMixLabel = nullptr;
    QTableWidget* primarySettingsUnifiedTable = nullptr;
    QSpinBox* primaryAddrSpin = nullptr;
    QSpinBox* primarySerialSpin = nullptr;
    QComboBox* primaryClassCombo = nullptr;
    QComboBox* primarySensorCombo = nullptr;
    QComboBox* primaryValveCombo = nullptr;
    bool primarySettingsSyncInProgress = false;
    bool primarySpinPairSyncInProgress = false;
    int primaryAddrSpinLastValue = 0;
    int primarySerialSpinLastValue = 0;
    QShortcut* keyCtrlTab;
    QTimer* timer1 = nullptr;
    QTimer* timer2 = nullptr;
    app::ui::controllers::DevicePollingController pollingController;
    app::ui::controllers::OperationQueueController operationQueue;
    app::ui::presenters::SettingsPresenter settingsPresenter;
    app::ui::presenters::PollingPresenter pollingPresenter;
    app::ui::presenters::WriteOperationsPresenter writeOperationsPresenter;
    app::ui::presenters::OperationQueuePresenter operationQueuePresenter;
    QVector<int> excluded;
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
    QHash<int, QPointer<app::ui::trend::TrendWindow>> trendWindows;
    QHash<int, QPointer<app::ui::systeminfo::SystemInfoWindow>> systemInfoWindows;
    QVector<int> excludedBackupForSelection;
    bool selectionCalibrationInProgress = false;

    void readSettingsFile();
    void setTempThresoldTableItem(int indexColumn, int value);
    void setGasMixTableItem(int type, int indexColumn, const QString& value);
    float getGasMixTableItem(int type, int indexColumn);
    void setItemColor(QTableWidgetItem* item, QColor color);
    bool IsRange(float value, float min, float max);
    void setThresoldTableItem(int indexColumn, const QString& value);
    void setEnabledLayout(QLayout* layout, bool enable);
    void setEnabledGasMixButtons(int gasMix, bool enable);
    bool verifyMethaneTable();
    bool verifyCarbonMonoxideTable();
    template<typename T>
    std::unique_ptr<std::vector<TableItem<T>>> getTableItems(QTableWidget* table, int row = 0);
    void initHotkeys();
    void queryRead(int netAddr);
    bool verifySettingsTab();
    void setRowColor(QTableWidget* table, int row, QColor color);
    void clearRow(QTableWidget* table, int row);
    void initUI();
    void setEnabledGasMixButton(int index, int gasMix, bool enable);
    void setVisibleLayout(QLayout* layout, bool visible);
    void incWork();
    void incCalib();
    void workTableResetVHeader(bool clear = false);
    void calibTableResetVHeader(bool clear = false);
    void setEnabledGasMixAllButton(int gasMix, bool enable);
    void rowsColorRedraw(QTableWidget* table);
    void resetWriteCalibAllState();
    void handleWriteTempDataMode(int addr);
    void handleWriteCalibMode();
    void handleWriteCalibAllMode(int addr);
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
    void handleResetCalibrationMode();
    void handleResetCountersMode();
    void handleResetLifetimeMode();
    void handleWaitWriteOkMode();
    void handleResetAllDevicesMode();
    void populateSystemInfoTable(QTableWidget* table,
                                 const domain::SgitemData& data,
                                 const device::DeviceCapabilities& caps,
                                 const QString& protocolName);
    void clearSystemInfoTable(QTableWidget* table);
    void handleSettingsTabFlow(int index, int addr);
    void openTrendWindowForRow(int row);
    void appendTrendSample(int absoluteAddr, const domain::SgitemData& data);
    void setResponseOk();
    void setResponseNoReply();
    void setResponseNA();
    void updateProtocolStatus(int index);
    void setupPrimarySettingsTabLayout();
    void setupWorkModeTabLayout();
    void setupCalibrationTabLayout();
    void applyTableTypography();
    void buildPrimarySettingsUnifiedTable();
    void applyPrimarySensorVisuals();
    void syncPrimarySettingsUnifiedFromLegacy();
    void syncPrimarySettingsLegacyFromUnified(int row);
    void syncPrimarySettingsLegacyForVerification();
    void syncExcludedRowInteractivity();
    void setRowExcluded(int row, bool exclude);
    bool hasAnyPolledConnectedDevice();
    bool isCalibrationEligibleRow(int row);
    void refreshActionButtonsState();
    void updateCalibrateSelectedActionState();
    void updateCurrentGasMixLabel(int gasMix);
    void showActionResultToast(const QString& text, bool success);
    void applySystemInfoGroupsStyle();
    void showTempCompChartFromContext();
    void openSystemInfoWindowForRow(int row);
    void updateOpenSystemInfoWindow(int absoluteAddr,
                                    const domain::SgitemData& data,
                                    const device::DeviceCapabilities& caps);
    void clearOpenSystemInfoWindow(int absoluteAddr);
    void handleSystemInfoContextAction(int requestedAbsoluteAddr,
                                       app::ui::systeminfo::SystemInfoWindow::ContextAction action);
    void tryAutoReconnectPort();
    void enqueueOperation(app::workflow::Mode mode, std::optional<uint32_t> deviceAddr = std::nullopt);

signals:
    void verifyData(bool success);
    void dataSent(QString text,bool success);
    void endDataSending();

private slots:
    void aboutButton();
    void verifyTempCompTab();
    void calibrateAll();
    void settingsButton();
    void startButton();
    void licenseButton();
    void defaultButton();
    void typeGasDetector();
    void gasMixRadionButtons();
    void verifyCalibrationTab();
    void nextTab();
    void settingsTabChanged();
    void readSettingsButton();
    void timerOverflow1();
    void timerOverflow2();
    void plusButton();
    void minusButton();
    void addrSpinChanged(int value);
    void addrSpinChanged2(int value);
    void writeButton();
    void tabChanged(int index);
    void tempCorrButton();
    void openJournalButton();
    void workTableMenu(QPoint pos);
    void calibrationTableMenu(QPoint pos);
    void openJournalMenu(uint SN);
    void resetDeviceMenu(uint addr);
    void resetCalibrationMenu(uint addr);
    void resetMenu(int mode);
    void registered();
    void resetAllDevicesButton();
    void togglePollRow(int row);
    void workOrCalibTableDoubleClicked(int row, int column);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    bool headerDragSelectionActive = false;
    bool suppressNextHeaderClick = false;
    int headerDragStartRow = -1;
    int headerDragEndRow = -1;
    QPointer<QHeaderView> activeHeaderForDrag;
    int autoReconnectTicksLeft = 0;
};
} // namespace app::ui

#endif // MAINWINDOW_H





