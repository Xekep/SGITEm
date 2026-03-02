#include "app/core/settings.h"
#include <QRegularExpression>

namespace app::core
{
Settings::Settings()
{
    if (!loadSettings())
        saveSettings();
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
    QSettings settings(settingsFile, QSettings::IniFormat);
    settings.sync();
    settings.beginGroup("GAS");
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
    settings.beginGroup("MAIN");
    PortName = settings.value("PortName").toString();
    LegacyProtocolEnabled = settings.value("LegacyProtocolEnabled", true).toBool();
    SignalStatsEnabled = settings.value("SignalStatsEnabled", true).toBool();
    settings.endGroup();

    const bool result = (settings.allKeys().count() == 0);

    return result;
}

void Settings::saveSettings()
{
    QSettings settings(settingsFile, QSettings::IniFormat);
    settings.beginGroup("GAS");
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
    settings.beginGroup("MAIN");
    settings.setValue("PortName", PortName);
    settings.setValue("LegacyProtocolEnabled", LegacyProtocolEnabled);
    settings.setValue("SignalStatsEnabled", SignalStatsEnabled);
    settings.endGroup();
    settings.sync();
}
} // namespace app::core


