#include <QApplication>
#include <QDate>
#include <QPoint>
#include <QStandardPaths>
#include <QWidget>
#include <cstdio>

#include "app/core/settings.h"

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

    return 0;
}
