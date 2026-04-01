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
           settings.contains(QStringLiteral("keygen/apiUseHttps")) ||
           settings.contains(QStringLiteral("keygen/localGenerationMode"));
}

void loadKeyGenConfigValues(QSettings& settings, app::keygen::KeyGenConfig* config)
{
    if (config == nullptr)
        return;

    config->apiHost = settings.value(QStringLiteral("keygen/apiHost"), config->apiHost).toString().trimmed();
    config->apiPort = settings.value(QStringLiteral("keygen/apiPort"), config->apiPort).toInt();
    config->apiUseHttps =
        settings.value(QStringLiteral("keygen/apiUseHttps"), config->apiUseHttps).toBool();
    config->localGenerationMode =
        settings.value(QStringLiteral("keygen/localGenerationMode"), config->localGenerationMode).toBool();
}

void scrubLegacySensitiveKeys(QSettings& settings)
{
    settings.remove(QStringLiteral("keygen/apiToken"));
    settings.remove(QStringLiteral("keygen/publicKey"));
    settings.remove(QStringLiteral("keygen/privateKey"));
    settings.sync();
}
}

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
    if (config == nullptr) {
        if (error != nullptr)
            *error = QStringLiteral("РќРµ Р·Р°РґР°РЅ РїРѕР»СѓС‡Р°С‚РµР»СЊ РєРѕРЅС„РёРіСѓСЂР°С†РёРё");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error != nullptr)
            *error = QStringLiteral("РќРµ СѓРґР°Р»РѕСЃСЊ РѕС‚РєСЂС‹С‚СЊ С„Р°Р№Р» РЅР°СЃС‚СЂРѕРµРє");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (!document.isObject()) {
        if (error != nullptr) {
            *error = parseError.error == QJsonParseError::NoError
                ? QStringLiteral("Р¤Р°Р№Р» РЅР°СЃС‚СЂРѕРµРє РЅРµ СЃРѕРґРµСЂР¶РёС‚ JSON-РѕР±СЉРµРєС‚")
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
    if (!fileInfo.dir().mkpath(QStringLiteral("."))) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось подготовить каталог для файла настроек");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось сохранить файл настроек: %1").arg(file.errorString());
        return false;
    }

    const QJsonDocument document(ToJson(false));
    if (file.write(document.toJson(QJsonDocument::Indented)) < 0) {
        if (error != nullptr)
            *error = QStringLiteral("Ошибка записи файла настроек: %1").arg(file.errorString());
        return false;
    }

    return true;
}
QJsonObject KeyGenConfig::ToJson(bool includeSensitive) const
{
    QJsonObject json;
    json["version"] = 2;
    json["apiHost"] = apiHost.trimmed();
    json["apiPort"] = apiPort;
    json["apiUseHttps"] = apiUseHttps;
    json["localGenerationMode"] = localGenerationMode;
    if (includeSensitive)
        json["apiToken"] = apiToken.trimmed();
    return json;
}

bool KeyGenConfig::FromJson(const QJsonObject& json, KeyGenConfig* config, QString* error)
{
    if (config == nullptr) {
        if (error != nullptr)
            *error = QStringLiteral("РќРµ Р·Р°РґР°РЅ РїРѕР»СѓС‡Р°С‚РµР»СЊ РєРѕРЅС„РёРіСѓСЂР°С†РёРё");
        return false;
    }

    if (!json.contains("apiHost") || !json.value("apiHost").isString()) {
        if (error != nullptr)
            *error = QStringLiteral("Р’ С„Р°Р№Р»Рµ РЅР°СЃС‚СЂРѕРµРє РѕС‚СЃСѓС‚СЃС‚РІСѓРµС‚ РїРѕР»Рµ apiHost");
        return false;
    }
    if (!json.contains("apiPort") || !json.value("apiPort").isDouble()) {
        if (error != nullptr)
            *error = QStringLiteral("Р’ С„Р°Р№Р»Рµ РЅР°СЃС‚СЂРѕРµРє РѕС‚СЃСѓС‚СЃС‚РІСѓРµС‚ РїРѕР»Рµ apiPort");
        return false;
    }
    if (!json.contains("apiUseHttps") || !json.value("apiUseHttps").isBool()) {
        if (error != nullptr)
            *error = QStringLiteral("Р’ С„Р°Р№Р»Рµ РЅР°СЃС‚СЂРѕРµРє РѕС‚СЃСѓС‚СЃС‚РІСѓРµС‚ РїРѕР»Рµ apiUseHttps");
        return false;
    }

    config->apiHost = json.value("apiHost").toString().trimmed();
    config->apiPort = json.value("apiPort").toInt();
    config->apiUseHttps = json.value("apiUseHttps").toBool();
    config->apiToken = json.contains("apiToken") ? json.value("apiToken").toString().trimmed() : QString();
    config->localGenerationMode = json.contains("localGenerationMode")
        ? json.value("localGenerationMode").toBool()
        : false;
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
    return true;
}

bool KeyGenConfig::canCheckKeys() const
{
    return true;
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
    return QString();
}

QString KeyGenConfig::apiValidationError() const
{
    if (apiHost.trimmed().isEmpty())
        return QStringLiteral("РќРµ Р·Р°РґР°РЅ С…РѕСЃС‚ API");
    if (apiPort <= 0 || apiPort > 65535)
        return QStringLiteral("РЈРєР°Р·Р°РЅ РЅРµРєРѕСЂСЂРµРєС‚РЅС‹Р№ РїРѕСЂС‚ API");
    if (apiToken.trimmed().isEmpty())
        return QStringLiteral("РќРµ Р·Р°РґР°РЅ С‚РѕРєРµРЅ API");
    if (!apiUseHttps && !isLocalApiHost())
        return QStringLiteral("Р”Р»СЏ СѓРґР°Р»С‘РЅРЅРѕРіРѕ API С‚СЂРµР±СѓРµС‚СЃСЏ HTTPS");
    return QString();
}
} // namespace app::keygen

