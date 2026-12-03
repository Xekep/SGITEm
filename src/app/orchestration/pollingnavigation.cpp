#include "app/orchestration/pollingnavigation.h"

#include <QDateTime>
#include <QTimer>

#include <algorithm>
#include <utility>

#include "app/core/utf8text.h"
#include "app/features/polldriverfeature.h"
#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/pollingconstants.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "workflow/workflowcontroller.h"

namespace app::orchestration
{
namespace
{
constexpr int kFirstPollingAddress = 1;
constexpr int kLastPollingAddress = 247;
constexpr int kInitialPollCount = 12;
constexpr int kMaxPollCount = std::min(polling::kWorkDeviceCount, polling::kCalibrationDeviceCount);
constexpr qint64 kPollingTabEntryIdleWaitMs = 0;
constexpr qint64 kSettingsToPollingIdleWaitMs = 200;

int MaxBaseAddress(int count)
{
    return std::max(kFirstPollingAddress, kLastPollingAddress - count + 1);
}
} // namespace

PollingNavigation::PollingNavigation(app::features::PollingVisualsFeature& visuals,
                                     app::features::PollingSignalFeature& signalFeature)
    : visuals_(visuals), signals_(signalFeature), tables_(visuals)
{
}

void PollingNavigation::Bind(Runtime runtime, QTableWidget& workTable, QTableWidget& calibrationTable,
                             Hooks hooks, int initialTabIndex)
{
    bindings_.emplace(Bindings{runtime, std::move(hooks)});
    lastTabIndex_ = initialTabIndex;

    tables_.Bind(
        workTable, calibrationTable, runtime.workflow.pollIndex,
        [&sessions = runtime.sessions](int row) {
            return row >= 0 && row < sessions.SessionCount() && sessions.StateAt(row).Connected;
        },
        [&sessions = runtime.sessions](int row) {
            return row >= 0 && row < sessions.SessionCount() && sessions.IsDeprecatedProtocolAt(row);
        },
        {
            .onRowChanged = [this](int row, bool excluded) { OnRowExclusionChanged(row, excluded); },
            .refreshSignalCells = [this]() { RefreshSignalCells(); },
            .refreshActionButtons = bindings_->hooks.refreshActionButtons,
            .refreshCalibrationSelection = bindings_->hooks.refreshCalibrationSelection,
            .refreshStopwatch = bindings_->hooks.refreshStopwatch
        });
    tables_.SetRange(kFirstPollingAddress, kInitialPollCount);
}

void PollingNavigation::ChangePollCount(int requestedCount)
{
    if (!bindings_)
        return;

    const auto& [runtime, hooks] = *bindings_;
    const int count = std::clamp(requestedCount, 1, kMaxPollCount);
    const int baseAddress = std::min(tables_.AddressAt(0), MaxBaseAddress(count));
    runtime.sessions.DisconnectAll();
    tables_.RefreshRange(baseAddress, count);
    if (hooks.syncSystemInfoPermissions)
        hooks.syncSystemInfoPermissions();
    if (hooks.refreshAddressControlPanel)
        hooks.refreshAddressControlPanel();
}

void PollingNavigation::ShiftBaseAddress(int step)
{
    if (!bindings_)
        return;

    const auto& [runtime, hooks] = *bindings_;
    const int count = tables_.ActiveCount();
    const int baseAddress = std::clamp(tables_.AddressAt(0) + step, kFirstPollingAddress, MaxBaseAddress(count));
    tables_.SetRange(baseAddress, count);
    visuals_.ClearAllDegraded();
    visuals_.ClearAllStale();
    visuals_.ClearAllPreserved();
    runtime.sessions.DisconnectAll();
    if (hooks.syncSystemInfoPermissions)
        hooks.syncSystemInfoPermissions();
    if (hooks.revisitCurrentTab)
        hooks.revisitCurrentTab();
    tables_.RestoreRowsForCurrentRange();
    RefreshSignalCells();
    if (hooks.refreshAddressControlPanel)
        hooks.refreshAddressControlPanel();
}

void PollingNavigation::ApplyDiscoveredAddresses(const QVector<int>& addresses)
{
    if (!bindings_ || addresses.isEmpty())
        return;

    const auto& hooks = bindings_->hooks;
    tables_.ApplyDiscoveredAddresses(addresses);
    if (hooks.syncSystemInfoPermissions)
        hooks.syncSystemInfoPermissions();
    if (hooks.refreshAddressControlPanel)
        hooks.refreshAddressControlPanel();
    if (hooks.refreshCalibrationSelection)
        hooks.refreshCalibrationSelection();
}

app::ui::AddressControlPanel::State PollingNavigation::AddressPanelState(int tabIndex, int settingsAddress) const
{
    const int count = bindings_ ? tables_.ActiveCount() : kInitialPollCount;
    const int baseAddress = tables_.AddressAt(0);
    return {
        .currentTabIndex = tabIndex,
        .settingsTabIndex = polling::kSettingsTabIndex,
        .workTabIndex = polling::kWorkTabIndex,
        .calibrationTabIndex = polling::kCalibrationTabIndex,
        .settingsAddress = settingsAddress,
        .pollCount = count,
        .maxPollCount = kMaxPollCount,
        .pollBase = baseAddress,
        .pollEnd = baseAddress + count - 1,
        .canShiftLeft = baseAddress > kFirstPollingAddress,
        .canShiftRight = baseAddress < MaxBaseAddress(count)
    };
}

std::optional<int> PollingNavigation::RowForAddress(int address) const
{
    const int row = address - tables_.AddressAt(0);
    if (row < 0 || row >= tables_.ActiveCount())
        return std::nullopt;
    return row;
}

QTableWidget* PollingNavigation::TableForTab(int index) const
{
    if (index == polling::kWorkTabIndex)
        return tables_.WorkTable();
    if (index == polling::kCalibrationTabIndex)
        return tables_.CalibrationTable();
    return nullptr;
}

void PollingNavigation::HandleTabChanged(int tabIndex)
{
    if (!bindings_)
        return;

    const auto& [runtime, hooks] = *bindings_;
    const bool fromSettings = lastTabIndex_ == polling::kSettingsTabIndex;
    const auto refreshControls = [&hooks]() {
        if (hooks.refreshAddressControlPanel)
            hooks.refreshAddressControlPanel();
        if (hooks.refreshActionButtons)
            hooks.refreshActionButtons();
    };

    app::presentation::controllers::TabFlowCoordinator::Context context{
        tabIndex,
        lastTabIndex_,
        polling::kWorkTabIndex,
        polling::kCalibrationTabIndex,
        polling::kDedicatedDeviceSessionIndex,
        polling::kPollDriverTickMs,
        runtime.workflow.pollIndex,
        [&runtime](int index) {
            if (runtime.workflow.mode() != app::workflow::Mode::WriteSettings && index < runtime.sessions.SessionCount())
                runtime.sessions.DisconnectAt(index);
        },
        [this](int index) { return TableForTab(index); },
        [this](QTableWidget* table, bool clear) { tables_.ResetHeader(*table, clear); },
        [&runtime]() { runtime.cadence.Reset(); },
        hooks.restartPolling,
        [&runtime](int intervalMs) { runtime.timer.start(intervalMs); },
        [this, &runtime, tabIndex, fromSettings]() {
            if (fromSettings)
            {
                runtime.workflow.resetWaitConnectState();
                runtime.sessions.DisconnectPollingSessions(polling::kDedicatedDeviceSessionIndex);
                tables_.MarkActiveRowsStale(false);
            }

            auto* workViewport = tables_.WorkTable()->viewport();
            auto* calibrationViewport = tables_.CalibrationTable()->viewport();
            workViewport->setUpdatesEnabled(false);
            calibrationViewport->setUpdatesEnabled(false);
            tables_.RedrawAllTables();
            RefreshSignalCells();
            workViewport->setUpdatesEnabled(true);
            calibrationViewport->setUpdatesEnabled(true);
            workViewport->update();
            calibrationViewport->update();

            runtime.driver.MarkPollingTabEntered(
                tabIndex, tables_.AddressAt(0), tables_.ActiveCount(), QDateTime::currentMSecsSinceEpoch(),
                fromSettings ? kSettingsToPollingIdleWaitMs : kPollingTabEntryIdleWaitMs);
        },
        [this, &runtime, &hooks, &refreshControls, fromSettings](int index, QTableWidget* table) {
            runtime.workflow.state.connectProbeBudget = 0;
            runtime.workflow.state.transientNoReplyBudget = 0;
            signals_.ResetScheduling();
            tables_.RedrawRows(*table);
            tables_.SyncExcludedRowInteractivity();
            if (fromSettings)
                RefreshRangeTables();
            if (index == polling::kCalibrationTabIndex && hooks.refreshCalibrationSelection)
                hooks.refreshCalibrationSelection();
            refreshControls();
        },
        [&refreshControls](int) { refreshControls(); }
    };
    tabFlow_.HandleTabChanged(context);
}

void PollingNavigation::RefreshRangeTables()
{
    if (bindings_)
        tables_.RefreshRange(tables_.AddressAt(0), tables_.ActiveCount());
}

void PollingNavigation::RefreshSignalCells(bool preserveExcluded)
{
    signals_.RefreshCellsForCurrentRange(tables_.AddressAt(0), tables_.ActiveCount(),
                                         tables_.ExcludedRows(), preserveExcluded);
}

void PollingNavigation::RefreshAfterBroadcastReset()
{
    tables_.MarkActiveRowsStale();
    tables_.RedrawAllTables();
    RefreshSignalCells(true);
}

void PollingNavigation::RefreshAfterAddressedReset(uint address)
{
    const int row = static_cast<int>(address) - tables_.AddressAt(0);
    tables_.MarkRowStale(row);
    tables_.RedrawAllTables();
    if (row >= 0)
        signals_.UpdateCellsForRow(row, static_cast<int>(address), tables_.ActiveCount(), tables_.ExcludedRows());
}

void PollingNavigation::ToggleHideExcludedRows()
{
    if (!bindings_)
        return;

    const bool hidden = tables_.ToggleHideExcludedRows();
    bindings_->runtime.statusBar.SetQuery(
        hidden ? app::core::utf8::u8s(u8"Неопросные строки скрыты")
               : app::core::utf8::u8s(u8"Неопросные строки показаны"));
}

void PollingNavigation::OnRowExclusionChanged(int row, bool excluded)
{
    const int address = tables_.AddressAt(row);
    if (!excluded)
        signals_.MarkSuccess(address);
    else if (bindings_->hooks.cancelPollForRow)
        bindings_->hooks.cancelPollForRow(row);

    signals_.UpdateCellsForRow(row, address, tables_.ActiveCount(), tables_.ExcludedRows());
}

bool PollingNavigation::HandleHeaderDragEvent(QObject* watched, QEvent* event, int tabIndex)
{
    return bindings_ && tables_.HandleHeaderDragEvent(watched, event, TableForTab(tabIndex));
}

bool PollingNavigation::HandleBulkExcludeEvent(QObject* watched, QEvent* event, int tabIndex)
{
    if (!bindings_)
        return false;

    const auto excludedCount = tables_.HandleBulkExcludeEvent(
        watched, event, TableForTab(tabIndex), bindings_->runtime.sessions.SessionCount());
    if (!excludedCount)
        return false;

    const auto message = *excludedCount > 0
        ? app::core::utf8::u8s(u8"Из опроса исключены строки в обрыве: %1").arg(*excludedCount)
        : app::core::utf8::u8s(u8"Строки в обрыве для исключения не найдены");
    bindings_->runtime.statusBar.SetQuery(message);
    return true;
}
} // namespace app::orchestration
