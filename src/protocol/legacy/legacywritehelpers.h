#ifndef LEGACYWRITEHELPERS_H
#define LEGACYWRITEHELPERS_H

#include <QByteArray>
#include <optional>
#include "protocol/model/sgitempayload.h"

namespace protocol::legacywritehelpers
{
void ClearCalibrationFields(protocol::model::SgitemData& data);
bool IsDecodedDataSane(const protocol::model::SgitemData& data);
QByteArray BuildPayload(const QByteArray& rawPayload,
                        const protocol::model::SgitemData& data,
                        std::optional<uint8_t> forcedNetAddr = std::nullopt);
} // namespace protocol::legacywritehelpers

#endif // LEGACYWRITEHELPERS_H

