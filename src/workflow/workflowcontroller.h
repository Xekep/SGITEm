#ifndef WORKFLOWCONTROLLER_H
#define WORKFLOWCONTROLLER_H

#include <optional>
#include <variant>
#include <QVector>
#include "calibrationbatch.h"
#include "rangeoperationprogress.h"
#include "workflowtypes.h"

namespace app::workflow
{
class WorkflowController
{
public:
    int pollIndex = 0;
    WorkflowState state;

    Mode mode() const { return mode_; }
    void transitionTo(Mode mode);
    bool startOperation(Mode mode, const OperationTarget& target);
    void startWriteConfirmation();
    std::optional<RangeSessionTarget> activeRangeSession() const;
    int takeUiOperationId();
    void startCalibrationBatch(CalibrationBatchRequest request);
    ActiveCalibrationBatch* activeCalibrationBatch();
    bool hasActiveRangeOperation() const { return !std::holds_alternative<std::monostate>(rangeProgress_); }
    template<typename Progress>
    Progress* activeRangeProgress() { return std::get_if<Progress>(&rangeProgress_); }

    void resetWaitConnectState();
    void primePollingWarmupBudgets(int activeDeviceCount,
                                   int transientMultiplier = 2,
                                   int transientBudgetCap = 6,
                                   int probeMultiplier = 2,
                                   int probeBudgetCap = 6);
    void advancePollIndex(const QVector<int>& excluded, int maxIndex);
    void normalizePollIndex(int maxIndex);
    void resumePolling();
    void resumePollingFromStart();

private:
    Mode mode_ = Mode::SendRequestData;
    std::variant<std::monostate, TemperatureCorrectionProgress, SingleCalibrationProgress,
                 AddressedResetProgress, CalibrationResetProgress, SessionWriteProgress, WriteConfirmationProgress,
                 ActiveCalibrationBatch> rangeProgress_;
};
} // namespace app::workflow

#endif // WORKFLOWCONTROLLER_H
