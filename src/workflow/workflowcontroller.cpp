#include "workflowcontroller.h"
#include <algorithm>
#include <utility>

namespace app::workflow
{
void WorkflowController::transitionTo(Mode mode)
{
    if (mode == mode_)
        return;
    // Queued operations and write confirmation go through their own entry points.
    switch (mode)
    {
    case Mode::SendRequestData:
    case Mode::WaitResponse:
    case Mode::WaitConnect:
    case Mode::NOP:
        rangeProgress_.emplace<std::monostate>();
        mode_ = mode;
        break;
    default:
        break;
    }
}

bool WorkflowController::startOperation(Mode mode, const OperationTarget& target)
{
    if (!acceptsOperationTarget(mode, target) || mode == Mode::WriteCalibAll)
        return false;

    switch (mode)
    {
    case Mode::WriteTempData:
        rangeProgress_.emplace<TemperatureCorrectionProgress>();
        break;
    case Mode::WriteCalib:
        rangeProgress_ = SingleCalibrationProgress{std::get<RangeSessionTarget>(target)};
        break;
    case Mode::ResetDevice:
        rangeProgress_ = AddressedResetProgress{std::get<DeviceAddress>(target)};
        break;
    case Mode::ResetCalibration:
        rangeProgress_ = CalibrationResetProgress{std::get<RangeSessionTarget>(target)};
        break;
    case Mode::ResetCounters:
    case Mode::ResetTempData:
        rangeProgress_ = SessionWriteProgress{std::get<RangeSessionTarget>(target)};
        break;
    default:
        rangeProgress_.emplace<std::monostate>();
        break;
    }
    mode_ = mode;
    return true;
}

std::optional<RangeSessionTarget> WorkflowController::activeRangeSession() const
{
    if (const auto* progress = std::get_if<SingleCalibrationProgress>(&rangeProgress_))
        return progress->target;
    if (const auto* progress = std::get_if<CalibrationResetProgress>(&rangeProgress_))
        return progress->target;
    if (const auto* progress = std::get_if<SessionWriteProgress>(&rangeProgress_))
        return progress->target;
    if (const auto* progress = std::get_if<WriteConfirmationProgress>(&rangeProgress_))
        return progress->target;
    return std::nullopt;
}

void WorkflowController::startWriteConfirmation()
{
    if (mode_ == Mode::WaitWriteOk)
        return;
    if (const auto target = activeRangeSession())
    {
        rangeProgress_ = WriteConfirmationProgress{*target};
        mode_ = Mode::WaitWriteOk;
    }
}

void WorkflowController::startCalibrationBatch(CalibrationBatchRequest request)
{
    rangeProgress_ = ActiveCalibrationBatch{std::move(request)};
    mode_ = Mode::WriteCalibAll;
}

ActiveCalibrationBatch* WorkflowController::activeCalibrationBatch()
{
    return activeRangeProgress<ActiveCalibrationBatch>();
}

int WorkflowController::takeUiOperationId()
{
    return std::exchange(state.uiOperationId, 0);
}

void WorkflowController::resetWaitConnectState()
{
    state.waitConnectTicks = 0;
    state.waitConnectProbeState = 0;
}

void WorkflowController::primePollingWarmupBudgets(int activeDeviceCount,
                                                   int transientMultiplier,
                                                   int transientBudgetCap,
                                                   int probeMultiplier,
                                                   int probeBudgetCap)
{
    const int active = std::max(1, activeDeviceCount);
    const int rawTransientBudget = std::max(1, active * transientMultiplier);
    state.transientNoReplyBudget = std::max(1, std::min(rawTransientBudget, transientBudgetCap));
    const int rawProbeBudget = std::max(1, active * probeMultiplier);
    state.connectProbeBudget = std::max(1, std::min(rawProbeBudget, probeBudgetCap));
}

void WorkflowController::advancePollIndex(const QVector<int>& excluded, int maxIndex)
{
    for (int i = 0; i <= maxIndex; ++i)
    {
        ++pollIndex;
        if (pollIndex > maxIndex || pollIndex < 0)
            pollIndex = 0;
        if (!excluded.contains(pollIndex))
            break;
    }
}

void WorkflowController::normalizePollIndex(int maxIndex)
{
    if (pollIndex < 0 || pollIndex > maxIndex)
        pollIndex = 0;
}

void WorkflowController::resumePolling()
{
    transitionTo(Mode::SendRequestData);
}

void WorkflowController::resumePollingFromStart()
{
    resumePolling();
    pollIndex = 0;
}
} // namespace app::workflow
