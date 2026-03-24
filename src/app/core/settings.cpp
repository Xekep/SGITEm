#include "app/core/settings.h"

#include <QDir>
#include <QGuiApplication>
#include <QPoint>
#include <QRegularExpression>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QWidget>

#include <algorithm>

namespace app::core
{
namespace
{
constexpr const char* kSettingsFileName = "settings.ini";
constexpr const char* kGasGroup = "Gas";
constexpr const char* kAppGroup = "App";
constexpr const char* kMainWindowGroup = "MainWindow";
constexpr const char* kMainWindowHeightKey = "Height";
constexpr const char* kMainWindowPosKey = "Pos";

QString resolveSettingsFilePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configDir.trimmed().isEmpty())
        configDir = QDir::currentPath();

    QDir dir(configDir);
    dir.mkpath(".");
    return dir.filePath(QString::fromLatin1(kSettingsFileName));
}

QSettings openSettings()
{
    return QSettings(resolveSettingsFilePath(), QSettings::IniFormat);
}
} // namespace

Settings::Settings()
{
    loadSettings();
}

float Settings::toFloat(QString string)
{
    return QLocale::c().toFloat(string);
}

QString Settings::toString(float value)
{
    QString string = QLocale::c().toString(value, 'f', 3);
    string.remove(QRegularExpression("0+$"));
    string.remove(QRegularExpression("\\.$"));
    return string;
}

bool Settings::loadSettings()
{
    QSettings settings = openSettings();
    settings.sync();

    settings.beginGroup(QString::fromLatin1(kGasGroup));
    auto readGasValue = [&settings](const QString& key, double defaultValue) {
        if (settings.contains(key))
            return settings.value(key).toString();
        return QString::number(defaultValue, 'f', 3);
    };

    MethaneThreshold1 = toFloat(readGasValue("MethaneThreshold1", 0.44));
    MethaneThreshold2 = toFloat(readGasValue("MethaneThreshold2", 0.88));
    MethaneOverload = toFloat(settings.value("MethaneOverload", 1.4).toString());
    CarbonMonoxideThreshold1 = toFloat(readGasValue("CarbonMonoxideThreshold1", 17.24));
    CarbonMonoxideThreshold2 = toFloat(readGasValue("CarbonMonoxideThreshold2", 86.21));
    CarbonMonoxideOverload = toFloat(settings.value("CarbonMonoxideOverload", 200).toString());
    MethaneGasMix1 = toFloat(settings.value("MethaneGasMix1", 0.25).toString());
    MethaneGasMix2 = toFloat(settings.value("MethaneGasMix2", 0.51).toString());
    MethaneGasMix3 = toFloat(settings.value("MethaneGasMix3", 0.94).toString());
    CarbonMonoxideGasMix1 = toFloat(settings.value("CarbonMonoxideGasMix1", 12.0).toString());
    CarbonMonoxideGasMix2 = toFloat(settings.value("CarbonMonoxideGasMix2", 93.0).toString());
    settings.endGroup();

    settings.beginGroup(QString::fromLatin1(kAppGroup));
    PortName = settings.value("PortName").toString();
    LegacyProtocolEnabled = settings.value("LegacyProtocolEnabled", true).toBool();
    SignalStatsEnabled = settings.value("SignalStatsEnabled", true).toBool();
    settings.endGroup();

    return true;
}

void Settings::saveSettings()
{
    QSettings settings = openSettings();

    settings.beginGroup(QString::fromLatin1(kGasGroup));
    settings.setValue("MethaneThreshold1", toString(MethaneThreshold1));
    settings.setValue("MethaneThreshold2", toString(MethaneThreshold2));
    settings.setValue("MethaneOverload", toString(MethaneOverload));
    settings.setValue("CarbonMonoxideThreshold1", toString(CarbonMonoxideThreshold1));
    settings.setValue("CarbonMonoxideThreshold2", toString(CarbonMonoxideThreshold2));
    settings.setValue("CarbonMonoxideOverload", toString(CarbonMonoxideOverload));
    settings.setValue("MethaneGasMix1", toString(MethaneGasMix1));
    settings.setValue("MethaneGasMix2", toString(MethaneGasMix2));
    settings.setValue("MethaneGasMix3", toString(MethaneGasMix3));
    settings.setValue("CarbonMonoxideGasMix1", toString(CarbonMonoxideGasMix1));
    settings.setValue("CarbonMonoxideGasMix2", toString(CarbonMonoxideGasMix2));
    settings.endGroup();

    settings.beginGroup(QString::fromLatin1(kAppGroup));
    settings.setValue("PortName", PortName);
    settings.setValue("LegacyProtocolEnabled", LegacyProtocolEnabled);
    settings.setValue("SignalStatsEnabled", SignalStatsEnabled);
    settings.endGroup();

    settings.sync();
}

QString Settings::settingsFilePath() const
{
    return resolveSettingsFilePath();
}

void Settings::restoreMainWindowState(QWidget& window) const
{
    QSettings settings = openSettings();
    settings.beginGroup(QString::fromLatin1(kMainWindowGroup));
    const int savedHeight = settings.value(QString::fromLatin1(kMainWindowHeightKey), window.height()).toInt();
    const QPoint savedPos = settings.value(QString::fromLatin1(kMainWindowPosKey), window.pos()).toPoint();
    settings.endGroup();

    window.resize(window.width(), std::max(window.minimumHeight(), savedHeight));

    const auto screens = QGuiApplication::screens();
    const bool posVisibleOnAnyScreen = std::any_of(
        screens.cbegin(),
        screens.cend(),
        [&savedPos](const QScreen* screen) {
            return screen != nullptr && screen->availableGeometry().contains(savedPos);
        });
    if (posVisibleOnAnyScreen)
        window.move(savedPos);
}

void Settings::saveMainWindowState(const QWidget& window) const
{
    QSettings settings = openSettings();
    settings.beginGroup(QString::fromLatin1(kMainWindowGroup));
    settings.setValue(QString::fromLatin1(kMainWindowHeightKey), window.height());
    settings.setValue(QString::fromLatin1(kMainWindowPosKey), window.pos());
    settings.endGroup();
    settings.sync();
}
} // namespace app::core
