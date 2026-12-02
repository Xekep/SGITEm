#pragma once

#include <optional>
#include "workflowtypes.h"

namespace app::workflow
{
struct TemperatureCorrectionProgress
{
    enum class Phase { Prepare, Reading, Writing, Connecting };

    Phase phase = Phase::Prepare;
    int nextTarget = 0;
    int connectRetries = 0;
    bool broadcastHandled = false;
};

struct SingleCalibrationProgress
{
    enum class Phase { Prepare, Reading, Connecting };

    RangeSessionTarget target;
    Phase phase = Phase::Prepare;
    int connectRetries = 0;
};

struct AddressedResetProgress
{
    enum class Phase { Prepare, Sending };

    DeviceAddress address;
    std::optional<SessionIndex> sendingSession = std::nullopt;
    Phase phase = Phase::Prepare;
    int waitTicks = 0;
};

struct CalibrationResetProgress
{
    enum class Phase { Prepare, Draining };

    RangeSessionTarget target;
    Phase phase = Phase::Prepare;
    int waitTicks = 0;
};

struct SessionWriteProgress
{
    RangeSessionTarget target;
};

struct WriteConfirmationProgress
{
    RangeSessionTarget target;
    int waitTicks = 0;
};
}
