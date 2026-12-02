#include "app/orchestration/calibrationorchestrator.h"

#include <algorithm>
#include <cmath>

namespace app::orchestration
{
namespace
{
using CellStatus = CalibrationOrchestrator::CellStatus;

struct GasMixRange
{
    double minimum;
    double maximum;
};

template <std::size_t N>
bool validateTable(const std::array<std::optional<double>, N>& readings,
                   const std::array<GasMixRange, N>& ranges,
                   std::array<CellStatus, N>& cells,
                   std::array<float, N>& normalizedValues)
{
    std::optional<numeric::fixed> previous;
    for (std::size_t i = 0; i < N; ++i)
    {
        const auto reading = readings[i];
        if (!reading || !std::isfinite(*reading) || *reading < 0 || *reading > numeric::fixed::MaxValue)
        {
            cells[i] = CellStatus::Error;
            previous.reset();
            continue;
        }

        constexpr double kMinimumFixedStep = 1.0 / 65536;
        const numeric::fixed value(*reading < kMinimumFixedStep ? 0.0 : *reading);
        normalizedValues[i] = value.toFloat();
        if (value < numeric::fixed(ranges[i].minimum) || value > numeric::fixed(ranges[i].maximum))
            cells[i] = CellStatus::Warning;
        if (previous && value <= *previous)
        {
            cells[i - 1] = CellStatus::Error;
            cells[i] = CellStatus::Error;
        }
        previous = value;
    }

    return std::none_of(cells.begin(), cells.end(), [](CellStatus cell) { return cell == CellStatus::Error; });
}
}

void CalibrationOrchestrator::SelectGasMix(int gasMix)
{
    if (calibrationTableValid_ && gasMix >= 0 && gasMix < 3)
        currentGasMix_ = gasMix;
}

bool CalibrationOrchestrator::CanCalibrateDevice(const device::DeviceSnapshot& snapshot) const
{
    return snapshot.state.Connected &&
           (currentGasMix_ != 2 || !snapshot.data || snapshot.data->Type.SensorType != FLAG_CO_TYPE);
}

CalibrationOrchestrator::GasMixValidation CalibrationOrchestrator::UpdateGasMixes(
    app::core::Settings& settings, const GasMixInput& input)
{
    const std::array methaneRanges{
        GasMixRange{MethaneGasMix1Min, MethaneGasMix1Max},
        GasMixRange{MethaneGasMix2Min, MethaneGasMix2Max},
        GasMixRange{MethaneGasMix3Min, MethaneGasMix3Max}
    };
    const std::array carbonMonoxideRanges{
        GasMixRange{CarbonMonoxideGasMix1Min, CarbonMonoxideGasMix1Max},
        GasMixRange{CarbonMonoxideGasMix2Min, CarbonMonoxideGasMix2Max}
    };

    GasMixValidation result;
    std::array<float, 3> methane{};
    std::array<float, 2> carbonMonoxide{};
    const bool methaneValid = validateTable(input.methane, methaneRanges, result.methane, methane);
    const bool carbonMonoxideValid = validateTable(input.carbonMonoxide, carbonMonoxideRanges,
                                                  result.carbonMonoxide, carbonMonoxide);
    result.valid = methaneValid && carbonMonoxideValid;
    calibrationTableValid_ = result.valid;
    if (result.valid)
    {
        auto& gas = settings.Gas();
        gas.methane.gasMix1 = methane[0];
        gas.methane.gasMix2 = methane[1];
        gas.methane.gasMix3 = methane[2];
        gas.carbonMonoxide.gasMix1 = carbonMonoxide[0];
        gas.carbonMonoxide.gasMix2 = carbonMonoxide[1];
        settings.saveSettings();
    }
    return result;
}

CalibrationOrchestrator::CalibrationBatchPlan CalibrationOrchestrator::BuildCalibrationBatchPlan(
    QVector<int> selectedRows, int activePollDeviceCount, int calibrationDeviceCount,
    const QVector<int>& excludedRows, const std::function<bool(int)>& canCalibrateRow) const
{
    selectedRows.removeIf([calibrationDeviceCount](int row) { return row < 0 || row >= calibrationDeviceCount; });
    std::sort(selectedRows.begin(), selectedRows.end());
    selectedRows.erase(std::unique(selectedRows.begin(), selectedRows.end()), selectedRows.end());

    CalibrationBatchPlan plan;
    plan.useSelectedRowsMode = selectedRows.size() > 1;
    if (!calibrationTableValid_ || !canCalibrateRow)
        return plan;

    const int limit = std::min(activePollDeviceCount, calibrationDeviceCount);
    const auto appendIfEligible = [&](int row) {
        if (row < limit && !excludedRows.contains(row) && canCalibrateRow(row))
            plan.targetRows.append(row);
    };

    if (plan.useSelectedRowsMode)
    {
        for (const int row : selectedRows)
            appendIfEligible(row);
    }
    else
    {
        for (int row = 0; row < limit; ++row)
            appendIfEligible(row);
    }
    return plan;
}

CalibrationOrchestrator::ActionState CalibrationOrchestrator::GetActionState(
    const CalibrationBatchPlan& plan, bool hasConnectedPolledDevice) const
{
    return {currentGasMix_, calibrationTableValid_, plan.useSelectedRowsMode,
            plan.ShouldStart(), hasConnectedPolledDevice};
}

CalibrationOrchestrator::TemperatureCorrectionPlan CalibrationOrchestrator::BuildTemperatureCorrectionPlan(
    int calibrationDeviceCount, const QVector<int>& excludedRows) const
{
    TemperatureCorrectionPlan plan;
    for (int row = 0; row < calibrationDeviceCount; ++row)
    {
        if (!excludedRows.contains(row))
            ++plan.progressTotal;
    }
    return plan;
}

std::vector<numeric::fixed> CalibrationOrchestrator::GasMixValuesForSensor(const app::core::Settings& settings,
                                                                           int sensorType) const
{
    if (sensorType == FLAG_CO_TYPE)
    {
        return {
            static_cast<numeric::fixed>(settings.Gas().carbonMonoxide.gasMix1),
            static_cast<numeric::fixed>(settings.Gas().carbonMonoxide.gasMix2)
        };
    }
    return {
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix1),
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix2),
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix3)
    };
}
} // namespace app::orchestration
