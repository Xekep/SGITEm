#include "keygenconfig.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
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
    config.localGenerationMode =
        settings.value("keygen/localGenerationMode", config.localGenerationMode).toBool();
    config.publicKey = NormalizeKeyMaterial(settings.value("keygen/publicKey", config.publicKey).toString());
    settings.remove("keygen/apiToken");
    settings.remove("keygen/privateKey");
    settings.sync();
    return config;
}

bool KeyGenConfig::LoadFromFile(const QString& filePath, KeyGenConfig* config, QString* error)
{
    if (config == nullptr) {
        if (error != nullptr)
            *error = QStringLiteral("Не задан получатель конфигурации");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось открыть файл настроек");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (!document.isObject()) {
        if (error != nullptr) {
            *error = parseError.error == QJsonParseError::NoError
                ? QStringLiteral("Файл настроек не содержит JSON-объект")
                : parseError.errorString();
        }
        return false;
    }

    return FromJson(document.object(), config, error);
}

void KeyGenConfig::Save() const
{
    QSettings settings;
    settings.setValue("keygen/apiHost", apiHost.trimmed());
    settings.setValue("keygen/apiPort", apiPort);
    settings.setValue("keygen/apiUseHttps", apiUseHttps);
    settings.setValue("keygen/localGenerationMode", localGenerationMode);
    settings.setValue("keygen/publicKey", NormalizeKeyMaterial(publicKey));
    settings.remove("keygen/apiToken");
    settings.remove("keygen/privateKey");
    settings.sync();
}

bool KeyGenConfig::SaveToFile(const QString& filePath, QString* error) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось сохранить файл настроек");
        return false;
    }

    const QJsonDocument document(ToJson(false));
    if (file.write(document.toJson(QJsonDocument::Indented)) < 0) {
        if (error != nullptr)
            *error = QStringLiteral("Ошибка записи файла настроек");
        return false;
    }

    return true;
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

QJsonObject KeyGenConfig::ToJson(bool includeSensitive) const
{
    QJsonObject json;
    json["version"] = 1;
    json["apiHost"] = apiHost.trimmed();
    json["apiPort"] = apiPort;
    json["apiUseHttps"] = apiUseHttps;
    json["localGenerationMode"] = localGenerationMode;
    json["publicKey"] = NormalizeKeyMaterial(publicKey);
    if (includeSensitive)
    {
        json["apiToken"] = apiToken.trimmed();
        json["privateKey"] = NormalizeKeyMaterial(privateKey);
    }
    return json;
}

bool KeyGenConfig::FromJson(const QJsonObject& json, KeyGenConfig* config, QString* error)
{
    if (config == nullptr) {
        if (error != nullptr)
            *error = QStringLiteral("Не задан получатель конфигурации");
        return false;
    }

    if (!json.contains("apiHost") || !json.value("apiHost").isString()) {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiHost");
        return false;
    }
    if (!json.contains("apiPort") || !json.value("apiPort").isDouble()) {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiPort");
        return false;
    }
    if (!json.contains("apiUseHttps") || !json.value("apiUseHttps").isBool()) {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiUseHttps");
        return false;
    }

    config->apiHost = json.value("apiHost").toString().trimmed();
    config->apiPort = json.value("apiPort").toInt();
    config->apiUseHttps = json.value("apiUseHttps").toBool();
    config->apiToken = json.contains("apiToken") ? json.value("apiToken").toString().trimmed() : QString();
    config->publicKey = NormalizeKeyMaterial(json.value("publicKey").toString());
    config->privateKey =
        json.contains("privateKey") ? NormalizeKeyMaterial(json.value("privateKey").toString()) : QString();
    config->localGenerationMode = json.contains("localGenerationMode")
        ? json.value("localGenerationMode").toBool()
        : !config->privateKey.isEmpty();
    return true;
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

bool KeyGenConfig::usesLocalGenerationMode() const
{
    return localGenerationMode;
}

bool KeyGenConfig::canGenerateKeys() const
{
    return generationValidationError().isEmpty();
}

bool KeyGenConfig::canCheckKeys() const
{
    return usesLocalGenerationMode() ? canCheckKeysLocally() : canCheckKeysViaApi();
}

bool KeyGenConfig::canCheckKeysLocally() const
{
    return NormalizeKeyMaterial(publicKey).isEmpty() == false;
}

bool KeyGenConfig::canCheckKeysViaApi() const
{
    return apiValidationError().isEmpty();
}

bool KeyGenConfig::canUseApi() const
{
    return apiValidationError().isEmpty();
}

bool KeyGenConfig::isLocalApiHost() const
{
    const QString host = apiHost.trimmed().toLower();
    return host == QStringLiteral("localhost") ||
           host == QStringLiteral("127.0.0.1") ||
           host == QStringLiteral("::1");
}

QString KeyGenConfig::generationValidationError() const
{
    if (NormalizeKeyMaterial(privateKey).isEmpty())
        return QStringLiteral("Не задан приватный ключ генератора");
    return QString();
}

QString KeyGenConfig::checkValidationError() const
{
    if (usesLocalGenerationMode())
    {
        if (NormalizeKeyMaterial(publicKey).isEmpty())
            return QStringLiteral("Не задан публичный ключ для локальной проверки");
        return QString();
    }

    const QString apiError = apiValidationError();
    if (!apiError.isEmpty())
        return apiError;

    return QString();
}

QString KeyGenConfig::apiValidationError() const
{
    if (apiHost.trimmed().isEmpty())
        return QStringLiteral("Не задан хост API");
    if (apiPort <= 0 || apiPort > 65535)
        return QStringLiteral("Указан некорректный порт API");
    if (apiToken.trimmed().isEmpty())
        return QStringLiteral("Не задан токен API");
    if (!apiUseHttps && !isLocalApiHost())
        return QStringLiteral("Для удалённого API требуется HTTPS");
    return QString();
}
} // namespace app::keygen

