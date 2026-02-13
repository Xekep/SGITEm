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
    QSettings* _settings = new QSettings(settingsFile, QSettings::IniFormat);
    _settings->sync();
    _settings->beginGroup("GAS");
    MethaneThresold1 = toFloat(_settings->value("MethaneThresold1", 0.44).toString());
    MethaneThresold2 = toFloat(_settings->value("MethaneThresold2", 0.88).toString());
    MethaneOverload = toFloat(_settings->value("MethaneOverload", 1.4).toString());
    CarbonMonoxideThresold1 = toFloat(_settings->value("CarbonMonoxideThresold1", 17.24).toString());
    CarbonMonoxideThresold2 = toFloat(_settings->value("CarbonMonoxideThresold2", 86.21).toString());
    CarbonMonoxideOverload = toFloat(_settings->value("CarbonMonoxideOverload", 200).toString());
    MethaneGasMix1 = toFloat(_settings->value("MethaneGasMix1", 0.25).toString());
    MethaneGasMix2 = toFloat(_settings->value("MethaneGasMix2", 0.51).toString());
    MethaneGasMix3 = toFloat(_settings->value("MethaneGasMix3", 0.94).toString());
    CarbonMonoxideGasMix1 = toFloat(_settings->value("CarbonMonoxideGasMix1", 12.0).toString());
    CarbonMonoxideGasMix2 = toFloat(_settings->value("CarbonMonoxideGasMix2", 93.0).toString());
    _settings->endGroup();
    _settings->beginGroup("MAIN");
    PortName = _settings->value("PortName").toString();
    LegacyProtocolEnabled = _settings->value("LegacyProtocolEnabled", true).toBool();
    _settings->endGroup();

    bool result = (_settings->allKeys().count() == 0);
    delete _settings;

    return result;
}

void Settings::saveSettings()
{
    QSettings* _settings = new QSettings(settingsFile, QSettings::IniFormat);
    _settings->beginGroup("GAS");
    _settings->setValue("MethaneThresold1", toString(MethaneThresold1));
    _settings->setValue("MethaneThresold2", toString(MethaneThresold2));
    _settings->setValue("MethaneOverload", toString(MethaneOverload));
    _settings->setValue("CarbonMonoxideThresold1", toString(CarbonMonoxideThresold1));
    _settings->setValue("CarbonMonoxideThresold2", toString(CarbonMonoxideThresold2));
    _settings->setValue("CarbonMonoxideOverload", toString(CarbonMonoxideOverload));
    _settings->setValue("MethaneGasMix1", toString(MethaneGasMix1));
    _settings->setValue("MethaneGasMix2", toString(MethaneGasMix2));
    _settings->setValue("MethaneGasMix3", toString(MethaneGasMix3));
    _settings->setValue("CarbonMonoxideGasMix1", toString(CarbonMonoxideGasMix1));
    _settings->setValue("CarbonMonoxideGasMix2", toString(CarbonMonoxideGasMix2));
    _settings->endGroup();
    _settings->beginGroup("MAIN");
    _settings->setValue("PortName", PortName);
    _settings->setValue("LegacyProtocolEnabled", LegacyProtocolEnabled);
    _settings->endGroup();
    _settings->sync();
    delete _settings;
}
} // namespace app::core

