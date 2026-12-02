#include <QApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QPoint>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>
#include <QWidget>
#include <cstdio>

#include "app/core/activationkeystore.h"
#include "app/core/settings.h"

namespace
{
int fail(const char* message)
{
    std::fprintf(stderr, "%s\n", message);
    return 1;
}

int checkActivationStorage()
{
    QApplication::setApplicationName(QStringLiteral("ActivationStorageSmoke-") +
                                     QUuid::createUuid().toString(QUuid::WithoutBraces));
    const app::core::ActivationKeyStore store;
    const auto keyPath = store.KeyFilePath();
    const QString testKey = QStringLiteral("test-key\r\n");
    const app::core::LegacyHardwareProfile profile{
        {QStringLiteral("winnt"), QStringLiteral("old-build"), QStringLiteral("windows"),
         QStringLiteral("old-version"), QStringLiteral("x86_64")},
        {QStringLiteral("00:11:22:33:44:55")}};

    if (!store.SaveKey(testKey) || store.ReadKey() != testKey)
        return fail("activation key did not round-trip byte for byte");
    if (!store.SaveLegacyProfile(testKey, profile) || store.ReadLegacyProfile(QStringLiteral("different-key")))
        return fail("legacy activation profile was not scoped to its key");
    const auto loadedProfile = store.ReadLegacyProfile(store.ReadKey());
    if (!loadedProfile || loadedProfile->platform != profile.platform || loadedProfile->adapters != profile.adapters)
        return fail("legacy activation profile was not restored");

    if (!store.DeleteKey() || QFileInfo::exists(keyPath) || store.ReadLegacyProfile(testKey))
        return fail("deleting the test key did not remove its legacy profile");
    const QDir directory = QFileInfo(keyPath).dir();
    if (!directory.mkdir(QStringLiteral("activation.key")) || store.SaveKey(testKey) || !QFileInfo(keyPath).isDir())
        return fail("activation storage did not report a blocked write");
    if (!directory.rmdir(QStringLiteral("activation.key")) || !QDir().rmdir(directory.absolutePath()))
        return fail("could not remove the isolated activation test directory");

    const auto machineId = QSysInfo::machineUniqueId();
    const auto expected = machineId.isEmpty() ? QByteArray{} :
        QCryptographicHash::hash("SGITEm:machine-id:v2:" + machineId, QCryptographicHash::Sha256).left(20);
    const app::core::HardwareFingerprintService fingerprints;
    if (fingerprints.BuildFingerprint() != expected)
        return fail("HWID must depend on the machine ID alone");
    return 0;
}
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("SGITEmTests"));
    QApplication::setApplicationName(QStringLiteral("AppSettingsSmoke"));

    app::core::Settings settings;
    if (!settings.settingsFilePath().endsWith(QStringLiteral("settings.ini")))
        return fail("settings file path must end with settings.ini");

    settings.App().portName = QStringLiteral("COM77");
    settings.App().legacyProtocolEnabled = false;
    settings.App().signalStatsEnabled = false;
    settings.saveSettings();

    app::core::Settings restoredSettings;
    if (restoredSettings.App().portName != QStringLiteral("COM77"))
        return fail("port name was not persisted");
    if (restoredSettings.App().legacyProtocolEnabled)
        return fail("legacy protocol flag was not persisted");
    if (restoredSettings.App().signalStatsEnabled)
        return fail("signal stats flag was not persisted");

    QWidget savedWindow;
    savedWindow.resize(640, 420);
    savedWindow.move(120, 140);
    settings.saveMainWindowState(savedWindow);

    QWidget restoredWindow;
    restoredWindow.resize(320, 240);
    restoredSettings.restoreMainWindowState(restoredWindow);
    if (restoredWindow.height() != 420)
        return fail("main window height was not restored");
    if (restoredWindow.pos() != QPoint(120, 140))
        return fail("main window position was not restored");

    const QDate activationDate(2026, 3, 25);
    app::core::Settings::saveActivationLatestDate(activationDate);
    if (app::core::Settings::loadActivationLatestDate() != activationDate)
        return fail("activation latest date was not persisted in shared settings store");

    return checkActivationStorage();
}
