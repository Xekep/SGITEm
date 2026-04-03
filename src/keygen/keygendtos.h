#ifndef KEYGENDTOS_H
#define KEYGENDTOS_H

#include <QString>
#include <QtGlobal>

#include "keycapabilities.h"

namespace app::keygen
{
struct KeyBuildRequest
{
    QString organisationName;
    int organisationId = 0;
    QString hwid;
    QString expireDate;
    KeyCapabilitiesMask capabilitiesMask = 0;
};

struct ParsedKeyDetails
{
    QString organisationName;
    int organisationId = 0;
    QString hwid;
    QString expireDate;
    KeyCapabilitiesMask capabilitiesMask = 0;
    qint64 generatedUtc = 0;
};
} // namespace app::keygen

#endif // KEYGENDTOS_H
