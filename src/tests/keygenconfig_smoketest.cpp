#include <QCoreApplication>
#include <QFile>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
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
    QCoreApplication::setOrganizationName(QStringLiteral("SGITEmTests"));
    QCoreApplication::setApplicationName(QStringLiteral("KeyGenConfigSmoke"));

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

    const QString normalized = KeyGenConfig::NormalizeKeyMaterial(
        QStringLiteral("-----BEGIN KEY-----\nabc123\n-----END KEY-----\n"));
    if (normalized != QStringLiteral("abc123"))
        return fail("key material normalization failed");

    KeyGenConfig savedConfig;
    savedConfig.apiHost = QStringLiteral("localhost");
    savedConfig.apiPort = 9443;
    savedConfig.apiUseHttps = true;
    savedConfig.apiToken = QStringLiteral("saved-token");
    savedConfig.publicKey = QStringLiteral("public-key");
    savedConfig.privateKey = QStringLiteral("private-key");
    savedConfig.Save();

    const KeyGenConfig loadedConfig = KeyGenConfig::Load();
    if (loadedConfig.apiHost != QStringLiteral("localhost"))
        return fail("Load must restore apiHost from QSettings");
    if (loadedConfig.apiPort != 9443)
        return fail("Load must restore apiPort from QSettings");
    if (loadedConfig.apiToken != QString())
        return fail("Load must not restore apiToken from QSettings");
    if (loadedConfig.privateKey != QString())
        return fail("Load must not restore privateKey from QSettings");
    if (loadedConfig.publicKey != QStringLiteral("public-key"))
        return fail("Load must restore publicKey from QSettings");

    QTemporaryDir tempDir;
    if (!tempDir.isValid())
        return fail("temporary directory was not created");

    const QString jsonPath = tempDir.filePath(QStringLiteral("keygen-config.json"));
    if (!savedConfig.SaveToFile(jsonPath))
        return fail("SaveToFile failed");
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
    if (fileConfig.privateKey != QString())
        return fail("LoadFromFile must not restore privateKey from sanitized export");

    KeyGenConfig importedWithSecrets;
    const QJsonObject secretJson{
        {"apiHost", QStringLiteral("localhost")},
        {"apiPort", 9443},
        {"apiUseHttps", true},
        {"apiToken", QStringLiteral("imported-token")},
        {"publicKey", QStringLiteral("public-key")},
        {"privateKey", QStringLiteral("private-key")}
    };
    QString importError;
    if (!KeyGenConfig::FromJson(secretJson, &importedWithSecrets, &importError))
        return fail("FromJson must still accept explicit secrets during import");
    if (importedWithSecrets.apiToken != QStringLiteral("imported-token"))
        return fail("FromJson must restore apiToken when provided explicitly");
    if (importedWithSecrets.privateKey != QStringLiteral("private-key"))
        return fail("FromJson must restore privateKey when provided explicitly");

    KeyGenConfig invalidJsonConfig;
    QString invalidJsonError;
    if (KeyGenConfig::FromJson(QJsonObject{}, &invalidJsonConfig, &invalidJsonError))
        return fail("FromJson must reject objects without apiHost");
    if (invalidJsonError.isEmpty())
        return fail("FromJson must report a validation error");

    return 0;
}
