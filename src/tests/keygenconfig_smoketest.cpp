#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QStandardPaths>
#include <cstdio>

#include "keygen/keygenconfig.h"

namespace
{
int fail(const char* message)
{
    std::fprintf(stderr, "%s\n", message);
    return 1;
}
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SGITEm"));
    QCoreApplication::setApplicationName(QStringLiteral("KeyGen"));

    using app::keygen::KeyGenConfig;

    KeyGenConfig remoteHttp;
    remoteHttp.apiHost = QStringLiteral("example.com");
    remoteHttp.apiPort = 8080;
    remoteHttp.apiToken = QStringLiteral("token");
    remoteHttp.apiUseHttps = false;
    if (remoteHttp.apiValidationError().isEmpty())
        return fail("remote HTTP API must be rejected");

    KeyGenConfig localHttp;
    localHttp.apiHost = QStringLiteral("localhost");
    localHttp.apiPort = 8080;
    localHttp.apiToken = QStringLiteral("token");
    localHttp.apiUseHttps = false;
    if (!localHttp.apiValidationError().isEmpty())
        return fail("localhost HTTP API should remain allowed");

    KeyGenConfig savedConfig;
    savedConfig.apiHost = QStringLiteral("localhost");
    savedConfig.apiPort = 9443;
    savedConfig.apiUseHttps = true;
    savedConfig.apiToken = QStringLiteral("saved-token");
    savedConfig.localGenerationMode = true;

    const QString jsonPath =
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("keygen-config-smoke.json"));
    QFile::remove(jsonPath);
    QString saveError;
    if (!savedConfig.SaveToFile(jsonPath, &saveError)) {
        return fail("SaveToFile failed");
    }
    if (!QFile::exists(jsonPath))
        return fail("SaveToFile did not create the file");

    KeyGenConfig fileConfig;
    QString fileError;
    if (!KeyGenConfig::LoadFromFile(jsonPath, &fileConfig, &fileError))
        return fail("LoadFromFile failed for a file created by SaveToFile");
    if (fileConfig.apiHost != QStringLiteral("localhost"))
        return fail("LoadFromFile must restore apiHost");
    if (fileConfig.apiToken != QString())
        return fail("LoadFromFile must not restore apiToken from sanitized export");
    if (!fileConfig.localGenerationMode)
        return fail("LoadFromFile must restore localGenerationMode");

    KeyGenConfig importedWithSecrets;
    const QJsonObject secretJson{
        {"apiHost", QStringLiteral("localhost")},
        {"apiPort", 9443},
        {"apiUseHttps", true},
        {"apiToken", QStringLiteral("imported-token")},
        {"localGenerationMode", true},
        {"publicKey", QStringLiteral("legacy-public")},
        {"privateKey", QStringLiteral("legacy-private")}
    };
    QString importError;
    if (!KeyGenConfig::FromJson(secretJson, &importedWithSecrets, &importError))
        return fail("FromJson must accept config with explicit apiToken");
    if (importedWithSecrets.apiToken != QStringLiteral("imported-token"))
        return fail("FromJson must restore apiToken when provided explicitly");
    if (!importedWithSecrets.localGenerationMode)
        return fail("FromJson must restore localGenerationMode");

    KeyGenConfig invalidJsonConfig;
    QString invalidJsonError;
    if (KeyGenConfig::FromJson(QJsonObject{}, &invalidJsonConfig, &invalidJsonError))
        return fail("FromJson must reject objects without apiHost");
    if (invalidJsonError.isEmpty())
        return fail("FromJson must report a validation error");

    QFile::remove(jsonPath);

    return 0;
}
