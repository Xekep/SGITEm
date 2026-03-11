#include "keygenconfig.h"

#include <QRegularExpression>
#include <QSettings>

namespace
{
constexpr const char* kDefaultPublicKey =
    "ABg95LVCuqrK5U1UO3sNj7xCPGDMYnSUU42seb6+IDgVkeAIUsRBQX8tlbRyV4YvEH8TQRSzj57ZFmckCmD40DxRz6oqgDz47JvnZqX/jvorr+fn/N+1tc35l5dt9k1oztFanGQi/L6lOrWfn+/itVOlNbWZnezSaHT4ajU2abkF5QV6O9fWYTc3jXNygehPVeWttCvo342JZsggaNZ6YbznRsvHFQ9gmwGM4z2MHsciY9iFEA1JxH6M7qNHL3Wi7gGRTiifHop2HLil/63X4gGjqFrT9WvkV0eLcx2fXuoapFBU4U1oTIvne1qbpW4eME9E8/l+u1hPnIPq2rvb9w==";
}

namespace app::keygen
{
KeyGenConfig KeyGenConfig::Load()
{
    QSettings settings;
    KeyGenConfig config;
    config.apiHost = settings.value("keygen/apiHost", config.apiHost).toString().trimmed();
    config.apiPort = settings.value("keygen/apiPort", config.apiPort).toInt();
    config.apiUseHttps = settings.value("keygen/apiUseHttps", config.apiUseHttps).toBool();
    config.apiToken = settings.value("keygen/apiToken", QString()).toString().trimmed();
    config.publicKey = NormalizeKeyMaterial(settings.value("keygen/publicKey", config.publicKey).toString());
    config.privateKey = NormalizeKeyMaterial(settings.value("keygen/privateKey", QString()).toString());
    return config;
}

void KeyGenConfig::Save() const
{
    QSettings settings;
    settings.setValue("keygen/apiHost", apiHost.trimmed());
    settings.setValue("keygen/apiPort", apiPort);
    settings.setValue("keygen/apiUseHttps", apiUseHttps);
    settings.setValue("keygen/apiToken", apiToken.trimmed());
    settings.setValue("keygen/publicKey", NormalizeKeyMaterial(publicKey));
    settings.setValue("keygen/privateKey", NormalizeKeyMaterial(privateKey));
}

QString KeyGenConfig::DefaultPublicKey()
{
    return QString::fromUtf8(kDefaultPublicKey);
}

QString KeyGenConfig::NormalizeKeyMaterial(QString value)
{
    value.remove(QRegularExpression("-----BEGIN[^-]+-----"));
    value.remove(QRegularExpression("-----END[^-]+-----"));
    value.remove(QRegularExpression("\\s+"));
    return value.trimmed();
}

RequesterSettings KeyGenConfig::requesterSettings() const
{
    RequesterSettings settings;
    settings.host = apiHost.trimmed();
    settings.port = apiPort;
    settings.useHttps = apiUseHttps;
    settings.token = apiToken.trimmed();
    return settings;
}

bool KeyGenConfig::canGenerateKeys() const
{
    return !NormalizeKeyMaterial(privateKey).isEmpty();
}

bool KeyGenConfig::canCheckKeys() const
{
    return !NormalizeKeyMaterial(publicKey).isEmpty();
}

bool KeyGenConfig::canUseApi() const
{
    return !apiHost.trimmed().isEmpty() && apiPort > 0 && !apiToken.trimmed().isEmpty();
}
} // namespace app::keygen
