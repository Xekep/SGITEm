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

bool isValidCalibrationCoord(const protocol::model::SgitemData& data,
                             const numeric::fixed& value,
                             protocol::model::SgitemData::ParseError parseError)
{
    if (data.HasParseError(parseError))
        return false;
    return isFiniteNonZero(value);
}

bool isStrictlyGreater(const numeric::fixed& lhs, const numeric::fixed& rhs)
{
    return lhs.toFloat() > rhs.toFloat();
}

bool isBentWrongWayForMethane(const protocol::model::SgitemData& data)
{
    if (data.HasParseError(protocol::model::SgitemData::ParseErrorA1) ||
        data.HasParseError(protocol::model::SgitemData::ParseErrorA2))
    {
        return false;
    }

    const double a1 = static_cast<double>(data.A1.toFloat());
    const double a2 = static_cast<double>(data.A2.toFloat());
    if (!std::isfinite(a1) || !std::isfinite(a2))
        return false;

    // CH4 characteristic is expected to be logarithmic-like.
    // If the second segment becomes flatter in the wrong direction,
    // mark calibration as suspicious.
    return a2 < a1;
}
} // namespace

bool CalibrationStatusChecker::IsCalibrationValid(const protocol::model::SgitemData& data, bool deprecatedProtocol)
{
    const bool pgs0ok = isValidCalibrationCoord(data, data.PGS0, protocol::model::SgitemData::ParseErrorPGS0);
    const bool upgs0ok = isValidCalibrationCoord(data, data.uPGS0, protocol::model::SgitemData::ParseErrorUPGS0);
    const bool pgs1ok = isValidCalibrationCoord(data, data.PGS1, protocol::model::SgitemData::ParseErrorPGS1);
    const bool upgs1ok = isValidCalibrationCoord(data, data.uPGS1, protocol::model::SgitemData::ParseErrorUPGS1);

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

    const bool pgs2ok = isValidCalibrationCoord(data, data.PGS2, protocol::model::SgitemData::ParseErrorPGS2);
    const bool upgs2ok = isValidCalibrationCoord(data, data.uPGS2, protocol::model::SgitemData::ParseErrorUPGS2);
    if (!(pgs0ok && upgs0ok && pgs1ok && upgs1ok && pgs2ok && upgs2ok))
        return false;

    if (!isStrictlyGreater(data.PGS1, data.PGS0) || !isStrictlyGreater(data.PGS2, data.PGS1))
        return false;
    if (!isStrictlyGreater(data.uPGS1, data.uPGS0) || !isStrictlyGreater(data.uPGS2, data.uPGS1))
        return false;
    if (isBentWrongWayForMethane(data))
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

