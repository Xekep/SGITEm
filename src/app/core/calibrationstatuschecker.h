#ifndef APP_CORE_CALIBRATIONSTATUSCHECKER_H
#define APP_CORE_CALIBRATIONSTATUSCHECKER_H

#include "protocol/model/sgitempayload.h"

namespace app::core
{
class CalibrationStatusChecker
{
public:
    static bool IsCalibrationValid(const domain::SgitemData& data, bool deprecatedProtocol);
};
} // namespace app::core

#endif // APP_CORE_CALIBRATIONSTATUSCHECKER_H
