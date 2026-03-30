#ifndef KEYGENCONFIG_H
#define KEYGENCONFIG_H

#include <QJsonObject>
#include <QString>
#include "requester.h"

namespace app::keygen
{
class KeyGenConfig
{
public:
    static KeyGenConfig Load();
    static bool LoadFromFile(const QString& filePath, KeyGenConfig* config, QString* error = nullptr);
    void Save() const;
    bool SaveToFile(const QString& filePath, QString* error = nullptr) const;

    static QString DefaultPublicKey();
    static QString NormalizeKeyMaterial(QString value);

    QJsonObject ToJson(bool includeSensitive = false) const;
    static bool FromJson(const QJsonObject& json, KeyGenConfig* config, QString* error = nullptr);

    RequesterSettings requesterSettings() const;
    bool usesLocalGenerationMode() const;
    bool canGenerateKeys() const;
    bool canCheckKeys() const;
    bool canCheckKeysLocally() const;
    bool canCheckKeysViaApi() const;
    bool canUseApi() const;
    bool isLocalApiHost() const;
    QString generationValidationError() const;
    QString checkValidationError() const;
    QString apiValidationError() const;

    QString apiHost = "localhost";
    int apiPort = 443;
    bool apiUseHttps = true;
    bool localGenerationMode = false;
    QString apiToken;
    QString publicKey = DefaultPublicKey();
    QString privateKey;
};
} // namespace app::keygen

#endif // KEYGENCONFIG_H
