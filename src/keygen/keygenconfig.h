#ifndef KEYGENCONFIG_H
#define KEYGENCONFIG_H

#include <QString>
#include "requester.h"

namespace app::keygen
{
class KeyGenConfig
{
public:
    static KeyGenConfig Load();
    void Save() const;

    static QString DefaultPublicKey();
    static QString NormalizeKeyMaterial(QString value);

    RequesterSettings requesterSettings() const;
    bool canGenerateKeys() const;
    bool canCheckKeys() const;
    bool canUseApi() const;

    QString apiHost = "localhost";
    int apiPort = 443;
    bool apiUseHttps = true;
    QString apiToken;
    QString publicKey = DefaultPublicKey();
    QString privateKey;
};
} // namespace app::keygen

#endif // KEYGENCONFIG_H
