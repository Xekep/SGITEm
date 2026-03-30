#include "app/orchestration/pollingresponseorchestrator.h"

#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/features/pollingtabsfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/presenters/polling/pollviewpresenter.h"
#include "device/protocolinfo.h"
#include "protocol/model/sgitempayload.h"

namespace app::orchestration
{
PollingResponseOrchestrator::PollingResponseOrchestrator(
    app::presentation::polling::PollViewPresenter& viewPresenter,
    app::features::PollingTabsFeature& tabsFeature,
    app::features::PollingVisualsFeature& visualsFeature,
    app::features::PollingSignalFeature& signalFeature,
    app::features::PollingStatusFeature& statusFeature)
    : viewPresenter_(viewPresenter)
    , tabsFeature_(tabsFeature)
    , visualsFeature_(visualsFeature)
    , signalFeature_(signalFeature)
    , statusFeature_(statusFeature)
{
}

const QVector<int>& PollingResponseOrchestrator::EmptyExcluded()
{
    static const QVector<int> kEmpty;
    return kEmpty;
}

namespace
{
void redrawVisiblePollingTables(const std::function<void(QTableWidget*)>& redrawPollingRows,
                                QTableWidget* workTable,
                                QTableWidget* calibrationTable)
{
    if (!redrawPollingRows)
        return;

    redrawPollingRows(workTable);
    if (calibrationTable != nullptr && calibrationTable != workTable)
        redrawPollingRows(calibrationTable);
}

void applySoftNoReplyVisuals(app::features::PollingVisualsFeature& visualsFeature,
                             app::features::PollingSignalFeature& signalFeature,
                             app::features::PollingStatusFeature& statusFeature,
                             const QVector<int>& excluded,
                             int baseAddr,
                             int index,
                             int activePollDeviceCount,
                             QTableWidget* workTable,
                             QTableWidget* calibrationTable,
                             app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator,
                             const std::function<void(QTableWidget*)>& redrawPollingRows)
{
    const int absoluteAddr = baseAddr + index;

    visualsFeature.ClearRowStale(index);
    visualsFeature.ClearPreservedRow(index);
    visualsFeature.SetNoReply(index, false);

    const bool hasVisibleData = visualsFeature.HasVisibleData(index, workTable, calibrationTable);
    const int tintSignalLevel =
        hasVisibleData ? signalFeature.TransientNoReplyTintSignalLevel(absoluteAddr) : -1;
    visualsFeature.SetDegradedSignalLevel(index, tintSignalLevel);

    signalFeature.UpdateCellsForRow(index, absoluteAddr, activePollDeviceCount, excluded);
    redrawVisiblePollingTables(redrawPollingRows, workTable, calibrationTable);

    if (statusBarCoordinator != nullptr)
        statusFeature.SetPollingExchangeResult(*statusBarCoordinator, absoluteAddr, false);
}
} // namespace

void PollingResponseOrchestrator::HandleSuccess(const SuccessArgs& context)
{
    const int absoluteAddr = context.baseAddr + context.index;
    const auto& excluded = context.excluded != nullptr ? *context.excluded : EmptyExcluded();

    visualsFeature_.ClearRowStale(context.index);
    visualsFeature_.ClearPreservedRow(context.index);
    visualsFeature_.ClearRowDegraded(context.index);
    signalFeature_.MarkSuccess(absoluteAddr);
    signalFeature_.RecordSuccess(absoluteAddr);

    app::presentation::polling::PollViewPresenter::SuccessContext presenterContext{
        context.tabIndex == context.workTabIndex,
        context.tabIndex == context.calibrationTabIndex,
        context.hasTempCompAccess,
        context.tempCompTableOk,
        context.deprecatedProtocol,
        context.baseAddr,
        context.index,
        context.activeTable,
        context.workTable,
        context.calibrationTable,
        context.data,
        context.capabilities,
        [this](int row, bool noReply) { visualsFeature_.SetNoReply(row, noReply); },
        [this, &context](int sampleAbsoluteAddr,
                         const protocol::model::SgitemData& rowData,
                         const device::DeviceCapabilities& rowCaps) {
            app::features::PollingTabsFeature::AppendTrendSampleContext appendContext{};
            appendContext.parent = context.parent;
            appendContext.portOpen = context.portOpen;
            appendContext.absoluteAddr = sampleAbsoluteAddr;
            appendContext.protocolName = context.protocolName;
            appendContext.data = &rowData;
            appendContext.capabilities = rowCaps;
            tabsFeature_.AppendTrendSample(appendContext);
        },
        [this]() { statusFeature_.SetResponseOk(); }
    };
    viewPresenter_.ApplySuccess(presenterContext);

    if (context.cacheRowState)
        context.cacheRowState(absoluteAddr, context.index, false, context.deprecatedProtocol);

    signalFeature_.UpdateCellsForRow(context.index, absoluteAddr, context.activePollDeviceCount, excluded);
    redrawVisiblePollingTables(context.redrawPollingRows, context.workTable, context.calibrationTable);

    if (context.statusBarCoordinator != nullptr)
        statusFeature_.SetPollingExchangeResult(*context.statusBarCoordinator, absoluteAddr, true);
}

void PollingResponseOrchestrator::HandleTransientNoReply(const TransientNoReplyArgs& context)
{
    const int absoluteAddr = context.baseAddr + context.index;
    const auto& excluded = context.excluded != nullptr ? *context.excluded : EmptyExcluded();

    signalFeature_.MarkNoReply(absoluteAddr);
    signalFeature_.RecordError(absoluteAddr);
    applySoftNoReplyVisuals(
        visualsFeature_,
        signalFeature_,
        statusFeature_,
        excluded,
        context.baseAddr,
        context.index,
        context.activePollDeviceCount,
        context.workTable,
        context.calibrationTable,
        context.statusBarCoordinator,
        context.redrawPollingRows);
}

void PollingResponseOrchestrator::HandleNoReply(const NoReplyArgs& context)
{
    const int absoluteAddr = context.baseAddr + context.index;
    const auto& excluded = context.excluded != nullptr ? *context.excluded : EmptyExcluded();

    visualsFeature_.ClearRowStale(context.index);
    visualsFeature_.ClearPreservedRow(context.index);
    signalFeature_.MarkNoReply(absoluteAddr);
    signalFeature_.RecordError(absoluteAddr);

    const bool shouldKeepLastData =
        signalFeature_.ShouldKeepLastDataOnNoReply(absoluteAddr) &&
        visualsFeature_.HasVisibleData(context.index, context.workTable, context.calibrationTable);
    if (shouldKeepLastData)
    {
        applySoftNoReplyVisuals(
            visualsFeature_,
            signalFeature_,
            statusFeature_,
            excluded,
            context.baseAddr,
            context.index,
            context.activePollDeviceCount,
            context.workTable,
            context.calibrationTable,
            context.statusBarCoordinator,
            context.redrawPollingRows);
        return;
    }

    visualsFeature_.ClearRowDegraded(context.index);
    visualsFeature_.SetNoReply(context.index, true);

    app::presentation::polling::PollViewPresenter::NoReplyContext presenterContext{
        context.baseAddr,
        context.index,
        context.activeTable,
        context.workTable,
        context.calibrationTable,
        [this](int row, bool noReply) { visualsFeature_.SetNoReply(row, noReply); },
        [this](int targetAbsoluteAddr) { tabsFeature_.ClearSystemInfoWindow(targetAbsoluteAddr); },
        [this]() { statusFeature_.SetResponseNoReply(); }
    };
    viewPresenter_.ApplyNoReply(presenterContext);

    if (context.cacheRowState)
        context.cacheRowState(absoluteAddr, context.index, true, false);

    signalFeature_.UpdateCellsForRow(context.index, absoluteAddr, context.activePollDeviceCount, excluded);
    redrawVisiblePollingTables(context.redrawPollingRows, context.workTable, context.calibrationTable);

    if (context.statusBarCoordinator != nullptr)
        statusFeature_.SetPollingExchangeResult(*context.statusBarCoordinator, absoluteAddr, false);
}

void PollingResponseOrchestrator::HandleAfterResponse(const AfterResponseArgs& context)
{
    app::presentation::polling::PollViewPresenter::AfterResponseContext presenterContext{
        context.isCalibrationTab,
        context.onCalibrationRefresh,
        []() {}
    };
    viewPresenter_.ApplyAfterResponse(presenterContext);
}
} // namespace app::orchestration
