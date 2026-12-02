#ifndef APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H
#define APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include <QVector>

#include "app/core/settings.h"
#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"

namespace app::orchestration
{
class CalibrationOrchestrator
{
public:
    enum class CellStatus { Normal, Warning, Error };

    struct GasMixInput
    {
        std::array<std::optional<double>, 3> methane;
        std::array<std::optional<double>, 2> carbonMonoxide;
    };

    struct GasMixValidation
    {
        std::array<CellStatus, 3> methane{};
        std::array<CellStatus, 2> carbonMonoxide{};
        bool valid = false;
    };

    struct CalibrationBatchPlan
    {
        bool useSelectedRowsMode = false;
        QVector<int> targetRows;

        bool ShouldStart() const { return !targetRows.isEmpty(); }
    };

    struct TemperatureCorrectionPlan
    {
        int progressTotal = 0;

        bool ShouldStart() const { return progressTotal > 0; }
    };

    struct ActionState
    {
        int gasMix = 0;
        bool tablesValid = false;
        bool useSelectedRows = false;
        bool calibrationEnabled = false;
        bool temperatureCorrectionEnabled = false;
    };

    app::presentation::presenters::CalibrationWritePresenter& WritePresenter() { return writePresenter_; }

    int CurrentGasMix() const { return currentGasMix_; }
    void SelectGasMix(int gasMix);
    bool CanCalibrateDevice(const device::DeviceSnapshot& snapshot) const;

    GasMixValidation UpdateGasMixes(app::core::Settings& settings, const GasMixInput& input);
    std::vector<numeric::fixed> GasMixValuesForSensor(const app::core::Settings& settings, int sensorType) const;

    CalibrationBatchPlan BuildCalibrationBatchPlan(QVector<int> selectedRows,
                                                   int activePollDeviceCount,
                                                   int calibrationDeviceCount,
                                                   const QVector<int>& excludedRows,
                                                   const std::function<bool(int)>& canCalibrateRow) const;
    ActionState GetActionState(const CalibrationBatchPlan& plan, bool hasConnectedPolledDevice) const;
    TemperatureCorrectionPlan BuildTemperatureCorrectionPlan(int calibrationDeviceCount,
                                                             const QVector<int>& excludedRows) const;

private:
    int currentGasMix_ = 0;
    bool calibrationTableValid_ = false;
    app::presentation::presenters::CalibrationWritePresenter writePresenter_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H
