#include "keygenconfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSettings>
#include <QStandardPaths>

namespace
{
QString keyGenConfigPath()
{
    const QString overridePath = qEnvironmentVariable("SGITEM_KEYGEN_CONFIG_PATH").trimmed();
    if (!overridePath.isEmpty())
        return overridePath;

    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir dir(baseDir);
    dir.mkpath(QStringLiteral("."));
    return dir.filePath(QStringLiteral("keygen-settings.json"));
}

QSettings makeLegacyKeyGenSettings()
{
    const QString organization = QCoreApplication::organizationName();
    const QString application = QCoreApplication::applicationName();
    if (!organization.isEmpty() && !application.isEmpty())
        return QSettings(organization, application);
    return QSettings();
}

bool hasStoredKeyGenConfig(QSettings& settings)
{
    return settings.contains(QStringLiteral("keygen/apiHost")) ||
           settings.contains(QStringLiteral("keygen/apiPort")) ||
           settings.contains(QStringLiteral("keygen/apiUseHttps"));
}

void loadKeyGenConfigValues(QSettings& settings, app::keygen::KeyGenConfig* config)
{
    if (config == nullptr)
        return;

    config->apiHost = settings.value(QStringLiteral("keygen/apiHost"), config->apiHost).toString().trimmed();
    config->apiPort = settings.value(QStringLiteral("keygen/apiPort"), config->apiPort).toInt();
    config->apiUseHttps = settings.value(QStringLiteral("keygen/apiUseHttps"), config->apiUseHttps).toBool();
}

void scrubLegacySensitiveKeys(QSettings& settings)
{
    settings.remove(QStringLiteral("keygen/apiToken"));
    settings.remove(QStringLiteral("keygen/localGenerationMode"));
    settings.remove(QStringLiteral("keygen/publicKey"));
    settings.remove(QStringLiteral("keygen/privateKey"));
    settings.sync();
}
} // namespace

namespace app::keygen
{
KeyGenConfig KeyGenConfig::Load()
{
    KeyGenConfig config;
    QString error;
    const QString configPath = keyGenConfigPath();
    if (QFile::exists(configPath) && LoadFromFile(configPath, &config, &error))
        return config;

    QSettings legacySettings = makeLegacyKeyGenSettings();
    if (hasStoredKeyGenConfig(legacySettings))
    {
        loadKeyGenConfigValues(legacySettings, &config);
        config.Save();
        scrubLegacySensitiveKeys(legacySettings);
    }
    return config;
}

bool KeyGenConfig::LoadFromFile(const QString& filePath, KeyGenConfig* config, QString* error)
{
    if (config == nullptr)
    {
        if (error != nullptr)
            *error = QStringLiteral("Не задан получатель конфигурации");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось открыть файл настроек");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (!document.isObject())
    {
        if (error != nullptr)
        {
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
    QString error;
    SaveToFile(keyGenConfigPath(), &error);
}

bool KeyGenConfig::SaveToFile(const QString& filePath, QString* error) const
{
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.dir().mkpath(QStringLiteral(".")))
    {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось подготовить каталог для файла настроек");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
    {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось сохранить файл настроек: %1").arg(file.errorString());
        return false;
    }

    const QJsonDocument document(ToJson(false));
    if (file.write(document.toJson(QJsonDocument::Indented)) < 0)
    {
        if (error != nullptr)
            *error = QStringLiteral("Ошибка записи файла настроек: %1").arg(file.errorString());
        return false;
    }

    return true;
}

QJsonObject KeyGenConfig::ToJson(bool includeSensitive) const
{
    QJsonObject json;
    json["version"] = 3;
    json["apiHost"] = apiHost.trimmed();
    json["apiPort"] = apiPort;
    json["apiUseHttps"] = apiUseHttps;
    if (includeSensitive)
        json["apiToken"] = apiToken.trimmed();
    return json;
}

bool KeyGenConfig::FromJson(const QJsonObject& json, KeyGenConfig* config, QString* error)
{
    if (config == nullptr)
    {
        if (error != nullptr)
            *error = QStringLiteral("Не задан получатель конфигурации");
        return false;
    }

    if (!json.contains("apiHost") || !json.value("apiHost").isString())
    {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiHost");
        return false;
    }
    if (!json.contains("apiPort") || !json.value("apiPort").isDouble())
    {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiPort");
        return false;
    }
    if (!json.contains("apiUseHttps") || !json.value("apiUseHttps").isBool())
    {
        if (error != nullptr)
            *error = QStringLiteral("В файле настроек отсутствует поле apiUseHttps");
        return false;
    }

    config->apiHost = json.value("apiHost").toString().trimmed();
    config->apiPort = json.value("apiPort").toInt();
    config->apiUseHttps = json.value("apiUseHttps").toBool();
    config->apiToken = json.contains("apiToken") ? json.value("apiToken").toString().trimmed() : QString();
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

bool KeyGenConfig::canGenerateKeys() const
{
    return buildprofile::kUsesEmbeddedKeys || canUseApi();
}

bool KeyGenConfig::canCheckKeys() const
{
    return buildprofile::kUsesEmbeddedKeys || canUseApi();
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
    return buildprofile::kUsesEmbeddedKeys ? QString() : apiValidationError();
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
