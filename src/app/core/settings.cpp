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
constexpr const char* kActivationGroup = "Activation";
constexpr const char* kMainWindowHeightKey = "Height";
constexpr const char* kMainWindowPosKey = "Pos";
constexpr const char* kActivationLatestKey = "Latest";
constexpr const char* kActivationLegacyLatestKey = "lastest";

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

    gas_.methane.threshold1 = toFloat(readGasValue("MethaneThreshold1", gas_.methane.threshold1));
    gas_.methane.threshold2 = toFloat(readGasValue("MethaneThreshold2", gas_.methane.threshold2));
    gas_.methane.overload = toFloat(settings.value("MethaneOverload", gas_.methane.overload).toString());
    gas_.carbonMonoxide.threshold1 =
        toFloat(readGasValue("CarbonMonoxideThreshold1", gas_.carbonMonoxide.threshold1));
    gas_.carbonMonoxide.threshold2 =
        toFloat(readGasValue("CarbonMonoxideThreshold2", gas_.carbonMonoxide.threshold2));
    gas_.carbonMonoxide.overload =
        toFloat(settings.value("CarbonMonoxideOverload", gas_.carbonMonoxide.overload).toString());
    gas_.methane.gasMix1 = toFloat(settings.value("MethaneGasMix1", gas_.methane.gasMix1).toString());
    gas_.methane.gasMix2 = toFloat(settings.value("MethaneGasMix2", gas_.methane.gasMix2).toString());
    gas_.methane.gasMix3 = toFloat(settings.value("MethaneGasMix3", gas_.methane.gasMix3).toString());
    gas_.carbonMonoxide.gasMix1 =
        toFloat(settings.value("CarbonMonoxideGasMix1", gas_.carbonMonoxide.gasMix1).toString());
    gas_.carbonMonoxide.gasMix2 =
        toFloat(settings.value("CarbonMonoxideGasMix2", gas_.carbonMonoxide.gasMix2).toString());
    settings.endGroup();

    settings.beginGroup(QString::fromLatin1(kAppGroup));
    app_.portName = settings.value("PortName").toString();
    app_.legacyProtocolEnabled = settings.value("LegacyProtocolEnabled", app_.legacyProtocolEnabled).toBool();
    app_.signalStatsEnabled = settings.value("SignalStatsEnabled", app_.signalStatsEnabled).toBool();
    settings.endGroup();

    return true;
}

void Settings::saveSettings()
{
    QSettings settings = openSettings();

    settings.beginGroup(QString::fromLatin1(kGasGroup));
    settings.setValue("MethaneThreshold1", toString(gas_.methane.threshold1));
    settings.setValue("MethaneThreshold2", toString(gas_.methane.threshold2));
    settings.setValue("MethaneOverload", toString(gas_.methane.overload));
    settings.setValue("CarbonMonoxideThreshold1", toString(gas_.carbonMonoxide.threshold1));
    settings.setValue("CarbonMonoxideThreshold2", toString(gas_.carbonMonoxide.threshold2));
    settings.setValue("CarbonMonoxideOverload", toString(gas_.carbonMonoxide.overload));
    settings.setValue("MethaneGasMix1", toString(gas_.methane.gasMix1));
    settings.setValue("MethaneGasMix2", toString(gas_.methane.gasMix2));
    settings.setValue("MethaneGasMix3", toString(gas_.methane.gasMix3));
    settings.setValue("CarbonMonoxideGasMix1", toString(gas_.carbonMonoxide.gasMix1));
    settings.setValue("CarbonMonoxideGasMix2", toString(gas_.carbonMonoxide.gasMix2));
    settings.endGroup();

    settings.beginGroup(QString::fromLatin1(kAppGroup));
    settings.setValue("PortName", app_.portName);
    settings.setValue("LegacyProtocolEnabled", app_.legacyProtocolEnabled);
    settings.setValue("SignalStatsEnabled", app_.signalStatsEnabled);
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
    const auto targetScreen = std::find_if(
        screens.cbegin(),
        screens.cend(),
        [&savedPos](const QScreen* screen) {
            return screen != nullptr && screen->availableGeometry().contains(savedPos);
        });
    if (targetScreen != screens.cend() && *targetScreen != nullptr)
    {
        const QRect available = (*targetScreen)->availableGeometry();
        const int maxX = available.left() + std::max(0, available.width() - window.width());
        const int maxY = available.top() + std::max(0, available.height() - window.height());
        const int x = std::clamp(savedPos.x(), available.left(), maxX);
        const int y = std::clamp(savedPos.y(), available.top(), maxY);
        window.move(x, y);
    }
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

QDate Settings::loadActivationLatestDate()
{
    QSettings settings = openSettings();
    settings.beginGroup(QString::fromLatin1(kActivationGroup));
    QVariant value = settings.value(QString::fromLatin1(kActivationLatestKey));
    if (!value.isValid())
        value = settings.value(QString::fromLatin1(kActivationLegacyLatestKey), QVariant(QDate::currentDate()));
    settings.endGroup();
    return value.toDate();
}

void Settings::saveActivationLatestDate(const QDate& date)
{
    QSettings settings = openSettings();
    settings.beginGroup(QString::fromLatin1(kActivationGroup));
    settings.setValue(QString::fromLatin1(kActivationLatestKey), date);
    settings.remove(QString::fromLatin1(kActivationLegacyLatestKey));
    settings.endGroup();
    settings.sync();
}
} // namespace app::core
