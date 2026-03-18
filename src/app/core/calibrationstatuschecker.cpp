#include "app/core/calibrationstatuschecker.h"

#include <cmath>

#include "protocol/model/sgitempayload.h"

namespace app::core
{
namespace
{
bool isFiniteNonZero(const numeric::fixed& value)
{
    const double v = static_cast<double>(value.toFloat());
    return std::isfinite(v) && std::abs(v) > 1e-9;
}

bool isValidCalibrationCoord(const domain::SgitemData& data,
                             const numeric::fixed& value,
                             domain::SgitemData::ParseError parseError)
{
    if (data.HasParseError(parseError))
        return false;
    return isFiniteNonZero(value);
}

bool isStrictlyGreater(const numeric::fixed& lhs, const numeric::fixed& rhs)
{
    return lhs.toFloat() > rhs.toFloat();
}
} // namespace

bool CalibrationStatusChecker::IsCalibrationValid(const domain::SgitemData& data, bool deprecatedProtocol)
{
    const bool pgs0ok = isValidCalibrationCoord(data, data.PGS0, domain::SgitemData::ParseErrorPGS0);
    const bool upgs0ok = isValidCalibrationCoord(data, data.uPGS0, domain::SgitemData::ParseErrorUPGS0);
    const bool pgs1ok = isValidCalibrationCoord(data, data.PGS1, domain::SgitemData::ParseErrorPGS1);
    const bool upgs1ok = isValidCalibrationCoord(data, data.uPGS1, domain::SgitemData::ParseErrorUPGS1);

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        if (!(pgs0ok && upgs0ok && pgs1ok && upgs1ok))
            return false;
        if (!isStrictlyGreater(data.PGS1, data.PGS0))
            return false;
        if (!isStrictlyGreater(data.uPGS1, data.uPGS0))
            return false;
        return true;
    }

    const bool pgs2ok = isValidCalibrationCoord(data, data.PGS2, domain::SgitemData::ParseErrorPGS2);
    const bool upgs2ok = isValidCalibrationCoord(data, data.uPGS2, domain::SgitemData::ParseErrorUPGS2);
    if (!(pgs0ok && upgs0ok && pgs1ok && upgs1ok && pgs2ok && upgs2ok))
        return false;

    if (!isStrictlyGreater(data.PGS1, data.PGS0) || !isStrictlyGreater(data.PGS2, data.PGS1))
        return false;
    if (!isStrictlyGreater(data.uPGS1, data.uPGS0) || !isStrictlyGreater(data.uPGS2, data.uPGS1))
        return false;

    // For modern CH4 require non-zero temperature compensation coefficients.
    if (!deprecatedProtocol)
    {
        if (!isFiniteNonZero(data.tcC0) ||
            !isFiniteNonZero(data.tcC1) ||
            !isFiniteNonZero(data.tcC2) ||
            !isFiniteNonZero(data.tcC3))
        {
            return false;
        }
    }

    return true;
}
} // namespace app::core

