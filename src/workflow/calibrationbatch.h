#pragma once

#include <vector>

#include <QVector>

#include "domain/fixed.h"

namespace app::workflow
{
struct CalibrationBatchRequest
{
    QVector<int> addresses;
    int gasMix = 0;
    unsigned int organizationId = 0;
    std::vector<numeric::fixed> methaneValues;
    std::vector<numeric::fixed> carbonMonoxideValues;
};

struct ActiveCalibrationBatch
{
    enum class Phase { Prepare, Connecting, Reading, Writing };

    CalibrationBatchRequest request;
    Phase phase = Phase::Prepare;
    int nextTarget = 0;
    int sessionIndex = -1;
    int connectRetries = 0;
    int writeWaitTicks = 0;
};
}
