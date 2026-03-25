#ifndef APP_ORCHESTRATION_POLLINGORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGORCHESTRATOR_H

#include <functional>
#include <optional>

#include <QPoint>
#include <QString>
#include <QVector>

#include "app/features/polldriverfeature.h"
#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/features/pollingtabsfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/orchestration/pollingresponseorchestrator.h"
#include "app/orchestration/pollingtableorchestrator.h"
#include "app/presentation/controllers/headerdragselectioncontroller.h"
#include "app/presentation/controllers/tabflowcoordinator.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/polling/pollenginecontroller.h"
#include "app/presentation/presenters/polling/pollheaderpresenter.h"
#include "app/presentation/presenters/polling/pollpresenter.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"
#include "app/presentation/presenters/polling/pollviewpresenter.h"

class QTableWidget;
class QWidget;
class QTimer;

namespace app::orchestration
{
class DeviceSessionManager;
class OperationOrchestrator;
class PrimarySettingsOrchestrator;
}

namespace app::presentation::controllers
{
class OperationQueueController;
class StatusBarCoordinator;
}

namespace app::presentation::presenters
{
class OperationQueuePresenter;
}

namespace app::workflow
{
class WorkflowController;
}

namespace app::ui::tabs
{
class PrimarySettingsTab;
}

namespace domain
{
class PrimarySettings;
class TempComp;
}

namespace app::orchestration
{
/// @brief Верхний фасад polling-подсистемы для UI-слоя.
///
/// Класс объединяет polling runtime, табличную визуализацию, контекстные меню
/// и реакции на переключение вкладок. `MainWindow` должен работать с polling
/// через этот фасад, а не собирать flow из внутренних polling-компонентов.
class PollingOrchestrator
{
public:
    static constexpr int kWorkDeviceCount = 32;
    static constexpr int kCalibrationDeviceCount = 32;
    static constexpr int kDedicatedDeviceSessionIndex = kWorkDeviceCount;
    static constexpr int kDeviceSessionCount = kDedicatedDeviceSessionIndex + 1;
    static constexpr int kPollDriverTickMs = 15;
    static constexpr int kAutoReconnectIntervalTicks = 67;
    static constexpr int kResetCalibrationDrainTicks = 80;
    static constexpr int kResetDeviceTimeoutTicks = 200;
    static constexpr int kBroadcastResetPollHoldMs = 1000;
    static constexpr qint64 kSignalTooltipRefreshIntervalMs = 350;
    static constexpr qint64 kPollingTabEntryIdleWaitMs = 0;
    static constexpr qint64 kSettingsToPollingIdleWaitMs = 200;

    using ResponseSuccessArgs = PollingResponseOrchestrator::SuccessArgs;
    using ResponseNoReplyArgs = PollingResponseOrchestrator::NoReplyArgs;
    using ResponseAfterArgs = PollingResponseOrchestrator::AfterResponseArgs;
    using CacheRowStateArgs = PollingTableOrchestrator::CacheRowStateArgs;
    using RestoreRowsArgs = PollingTableOrchestrator::RestoreRowsArgs;
    using RowVisibilityArgs = PollingTableOrchestrator::RowVisibilityArgs;
    using SyncExcludedRowInteractivityArgs = PollingTableOrchestrator::SyncExcludedRowInteractivityArgs;
    using RedrawRowsArgs = PollingTableOrchestrator::RedrawRowsArgs;
    using RedrawAllTablesArgs = PollingTableOrchestrator::RedrawAllTablesArgs;
    using RedrawTableForTabArgs = PollingTableOrchestrator::RedrawTableForTabArgs;

    /// @brief Аргументы UI-реакции на смену вкладки без прямого знания о polling internals.
    struct UiTabChangeArgs
    {
        int newTabIndex = 0;
        int pollBaseAddress = 0;
        int activeDeviceCount = 0;
        QTimer* pollTimer = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        QVector<int>* excludedRows = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        app::features::PollDriverFeature* pollDriverFeature = nullptr;
        std::function<void(QTableWidget*, bool)> resetTableHeader;
        std::function<void()> redrawAllPollingTables;
        std::function<void(QTableWidget*)> redrawPollingRows;
        std::function<void()> refreshSignalCellsForCurrentRange;
        std::function<void()> syncExcludedRowInteractivity;
        std::function<void()> applyPolledDeviceCountToTables;
        std::function<void()> refreshCalibrationSelection;
        std::function<void()> updateAddressControlPanel;
        std::function<void()> refreshActionButtonsState;
    };

    /// @brief Аргументы одного UI-tick, который совмещает polling и settings-flow.
    struct UiTickArgs
    {
        bool portOpen = false;
        int tabIndex = 0;
        int settingsAddress = 0;
        int pollBaseAddress = 0;
        int activeDeviceCount = 0;
        bool legacyFallbackEnabled = true;
        bool hasTempCompAccess = false;
        bool tempCompTableValid = true;
        QWidget* parent = nullptr;
        QTimer* pollTimer = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        QVector<int>* excludedRows = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::presentation::presenters::OperationQueuePresenter* operationQueuePresenter = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        app::features::PollDriverFeature* pollDriverFeature = nullptr;
        PrimarySettingsOrchestrator* primarySettingsOrchestrator = nullptr;
        OperationOrchestrator* operationOrchestrator = nullptr;
        app::ui::tabs::PrimarySettingsTab* primarySettingsTab = nullptr;
        domain::PrimarySettings* pendingPrimarySettings = nullptr;
        domain::TempComp* pendingTempCompSettings = nullptr;
        bool* shouldWriteTempCompAfterPrimary = nullptr;
        std::function<void()> tryAutoReconnectPort;
        std::function<void()> refreshActionButtonsState;
        std::function<void()> refreshCalibrationSelection;
        std::function<void(QTableWidget*)> redrawPollingRows;
        std::function<void(int)> tickRangeWriteOperation;
        std::function<void(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)> cachePollingRowState;
        std::function<void(bool)> emitVerifyDataForCurrentOperation;
        std::function<void(const QString&, bool)> emitDataSentForCurrentOperation;
        std::function<void()> emitEndDataSendingForCurrentOperation;
    };

    /// @brief Аргументы обновления числа опрашиваемых устройств.
    struct UiPollCountChangeArgs
    {
        int requestedPollCount = 1;
        int* pollDeviceCountCurrent = nullptr;
        int* pollBaseAddressCurrent = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<void()> applyPolledDeviceCountToTables;
        std::function<void()> syncSystemInfoPermissions;
        std::function<void()> refreshAddressControlPanel;
    };

    /// @brief Аргументы перерисовки панели адресов polling-окна.
    struct UiAddressPanelArgs
    {
        int currentTabIndex = 0;
        int settingsAddress = 0;
        int pollDeviceCount = 1;
        int pollBaseAddress = 1;
        std::function<void(int currentTabIndex,
                           int settingsAddress,
                           int activeCount,
                           int maxCount,
                           int pollBase,
                           int pollEnd,
                           bool canShiftLeft,
                           bool canShiftRight)> applyPanelState;
    };

    /// @brief Аргументы смены базового адреса polling-окна.
    struct UiPollBaseAddressChangeArgs
    {
        int newBaseAddress = 1;
        int* pollBaseAddressCurrent = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<void()> rebuildVisibleExcludedRows;
        std::function<void()> syncSystemInfoPermissions;
        std::function<void()> onTabChangedCurrentIndex;
        std::function<void()> restorePollingRowsForCurrentRange;
        std::function<void()> refreshSignalCellsForCurrentRange;
        std::function<void()> refreshAddressControlPanel;
    };

    /// @brief Аргументы одного тика активного диапазона polling.
    struct ActiveRangeArgs
    {
        bool portOpen = false;
        int tabIndex = 0;
        int workModeTabIndex = 0;
        int calibrationTabIndex = 0;
        int pollBaseAddress = 0;
        int activeDeviceCount = 0;
        bool legacyFallbackEnabled = true;
        bool hasTempCompAccess = false;
        bool tempCompTableValid = true;
        QWidget* parent = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        QVector<int>* excludedRows = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::presentation::presenters::OperationQueuePresenter* operationQueuePresenter = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<void()> refreshActionButtons;
        std::function<void()> refreshCalibrationSelection;
        std::function<void(QTableWidget*)> redrawPollingRows;
        std::function<void(int)> tickRangeWriteOperation;
        std::function<void(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)> cachePollingRowState;
    };

    /// @brief Аргументы контекстного меню таблицы рабочего режима.
    struct WorkContextMenuArgs
    {
        int row = -1;
        int pollBaseAddress = 0;
        int workDeviceCount = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        QVector<int>* excludedRows = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
        std::function<void(int, const QString&, bool)> emitDataSent;
        std::function<bool(const QString&)> hasAccess;
        std::function<void(app::workflow::Mode, uint32_t)> enqueueLoading;
        std::function<void(uint)> onResetDevice;
    };

    /// @brief Аргументы контекстного меню таблицы градуировки.
    struct CalibrationContextMenuArgs
    {
        int row = -1;
        int pollBaseAddress = 0;
        int workDeviceCount = 0;
        int currentGasMix = 0;
        int gasMix2Value = 0;
        int gasMix3Value = 0;
        int coSensorTypeFlag = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        QVector<int>* excludedRows = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
        std::function<void(int, const QString&, bool)> emitDataSent;
        std::function<bool(const QString&)> hasAccess;
        std::function<void(app::workflow::Mode, uint32_t)> enqueueLoading;
        std::function<void()> onCalibrateCurrentPgs;
        std::function<void(uint)> onResetCalibration;
        std::function<void(uint)> onResetDevice;
    };

    /// @brief Низкоуровневые аргументы tab-flow внутри polling-подсистемы.
    struct TabChangeArgs
    {
        int newTabIndex = 0;
        int lastTabIndex = 0;
        int settingsTabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        int dedicatedSessionIndex = 0;
        int pollDriverTickMs = 0;
        qint64 settingsToPollingIdleWaitMs = 0;
        qint64 pollingTabEntryIdleWaitMs = 0;
        int pollBaseAddress = 0;
        int activeDeviceCount = 0;
        QTimer* pollTimer = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        QVector<int>* excludedRows = nullptr;
        app::workflow::WorkflowController* workflow = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        app::features::PollDriverFeature* pollDriverFeature = nullptr;
        std::function<void(QTableWidget*, bool)> resetTableHeader;
        std::function<void()> redrawAllPollingTables;
        std::function<void(QTableWidget*)> redrawPollingRows;
        std::function<void()> refreshSignalCellsForCurrentRange;
        std::function<void()> syncExcludedRowInteractivity;
        std::function<void()> applyPolledDeviceCountToTables;
        std::function<void()> refreshCalibrationSelection;
        std::function<void()> updateAddressControlPanel;
        std::function<void()> refreshActionButtonsState;
    };

    PollingOrchestrator()
        : pollingResponseOrchestrator_(pollViewPresenter_,
                                       pollingTabsFeature_,
                                       pollingVisualsFeature_,
                                       pollingSignalFeature_,
                                       pollingStatusFeature_)
    {
    }

    void Initialize(int activeDeviceCount)
    {
        pollingVisualsFeature_.Initialize(activeDeviceCount);
        pollingSignalFeature_.ResetScheduling();
        pollCadenceController_.Reset();
    }

    app::presentation::polling::PollCadenceController& Cadence() { return pollCadenceController_; }
    app::features::PollingSignalFeature& Signals() { return pollingSignalFeature_; }
    app::features::PollingStatusFeature& Status() { return pollingStatusFeature_; }
    app::features::PollingVisualsFeature& Visuals() { return pollingVisualsFeature_; }
    app::presentation::polling::PollRowStylePresenter& RowStylePresenter() { return pollRowStylePresenter_; }

    void HandleSuccess(const ResponseSuccessArgs& args) { pollingResponseOrchestrator_.HandleSuccess(args); }
    void HandleNoReply(const ResponseNoReplyArgs& args) { pollingResponseOrchestrator_.HandleNoReply(args); }
    void HandleAfterResponse(const ResponseAfterArgs& args) { pollingResponseOrchestrator_.HandleAfterResponse(args); }

    void CacheRowState(const CacheRowStateArgs& args) { pollingTableOrchestrator_.CacheRowState(args); }
    void RestoreRowsForCurrentRange(const RestoreRowsArgs& args) { pollingTableOrchestrator_.RestoreRowsForCurrentRange(args); }
    void ApplyRowVisibility(const RowVisibilityArgs& args) const { pollingTableOrchestrator_.ApplyRowVisibility(args); }
    bool ToggleHideExcludedRows(const RowVisibilityArgs& args) { return pollingTableOrchestrator_.ToggleHideExcludedRows(args); }
    void SyncExcludedRowInteractivity(const SyncExcludedRowInteractivityArgs& args) const
    {
        pollingTableOrchestrator_.SyncExcludedRowInteractivity(args);
    }
    void RedrawRows(const RedrawRowsArgs& args) const { pollingTableOrchestrator_.RedrawRows(args); }
    void RedrawAllTables(const RedrawAllTablesArgs& args) const { pollingTableOrchestrator_.RedrawAllTables(args); }
    void RedrawTableForTab(const RedrawTableForTabArgs& args) const
    {
        pollingTableOrchestrator_.RedrawTableForTab(args);
    }

    /// @brief Нормализует количество адресов в текущем polling-окне.
    static int ActivePollDeviceCount(int currentCount);

    /// @brief Обрабатывает смену вкладки со стороны окна.
    void HandleUiTabChanged(const UiTabChangeArgs& args, int& lastTabIndex);

    /// @brief Выполняет один UI-tick polling/settings runtime.
    void TickUi(const UiTickArgs& args);

    /// @brief Применяет новое количество опрашиваемых адресов.
    void HandleUiPollCountChanged(const UiPollCountChangeArgs& args) const;

    /// @brief Пересчитывает состояние панели адресов для текущего окна опроса.
    void RefreshUiAddressPanel(const UiAddressPanelArgs& args) const;

    /// @brief Обрабатывает смену базового адреса polling-окна.
    void HandleUiPollBaseAddressChanged(const UiPollBaseAddressChangeArgs& args);
    void HandleTabChanged(const TabChangeArgs& args, int& lastTabIndex);

    /// @brief Выполняет один polling-проход по активному диапазону.
    void TickActiveRange(const ActiveRangeArgs& args);

    /// @brief Показывает контекстное меню рабочего режима.
    void ShowWorkContextMenu(const WorkContextMenuArgs& args);

    /// @brief Показывает контекстное меню градуировки.
    void ShowCalibrationContextMenu(const CalibrationContextMenuArgs& args);
    void SyncSystemInfoPermissions(
        const app::features::devicewindows::DeviceWindowsFeature::SyncSystemInfoPermissionsContext& context);
    void OpenTrendWindowForRow(const app::features::PollingTabsFeature::OpenTrendWindowContext& context);
    void ShowTempCompChart(const app::ui::services::TempCompChartService::Context& context);
    void ResetForPortStarted();
    void ResetForPortStopped();
    void ResetCadence();
    void CloseAllWindows();

    /// @brief Сбрасывает флаг подавления следующего клика по header после drag-selection.
    bool ConsumeSuppressNextHeaderClick();

    /// @brief Передаёт mouse/header-событие в контроллер drag-selection.
    bool HandleHeaderDragEvent(
        QObject* watched,
        QEvent* event,
        const app::presentation::controllers::HeaderDragSelectionController::Context& context);

    /// @brief Применяет подсветку header для активной строки и исключённых адресов.
    void ApplyHeaderHighlight(QTableWidget* table,
                              QItemSelectionModel* selectionModel,
                              int activePollRow,
                              const QVector<int>& excludedRows,
                              const QColor& invertedBackground,
                              const QColor& invertedForeground,
                              const QColor& activePollBackground,
                              const QColor& activePollForeground) const;

private:
    app::presentation::polling::PollCadenceController pollCadenceController_;
    app::presentation::polling::PollEngineController pollEngineController_;
    app::features::PollingSignalFeature pollingSignalFeature_;
    app::features::PollingStatusFeature pollingStatusFeature_;
    app::features::PollingTabsFeature pollingTabsFeature_;
    app::features::PollingVisualsFeature pollingVisualsFeature_;
    app::presentation::controllers::HeaderDragSelectionController headerDragSelectionController_;
    app::presentation::controllers::TabFlowCoordinator tabFlowCoordinator_;
    app::presentation::polling::PollPresenter pollPresenter_;
    app::presentation::polling::PollViewPresenter pollViewPresenter_;
    app::presentation::polling::PollRowStylePresenter pollRowStylePresenter_;
    app::presentation::polling::PollHeaderPresenter pollHeaderPresenter_;
    PollingResponseOrchestrator pollingResponseOrchestrator_;
    PollingTableOrchestrator pollingTableOrchestrator_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGORCHESTRATOR_H
