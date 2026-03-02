#ifndef SETTINGS_H
#define SETTINGS_H

#include <QSettings>
#include <QString>
#include <QLocale>
#include <QDir>

#define MethaneGasMix1Min 0.20
#define MethaneGasMix1Max 0.28
#define MethaneGasMix2Min 0.46
#define MethaneGasMix2Max 0.54
#define MethaneGasMix3Min 0.88
#define MethaneGasMix3Max 1.0
#define CarbonMonoxideGasMix1Min 10.0
#define CarbonMonoxideGasMix1Max 12.6
#define CarbonMonoxideGasMix2Min 86.0
#define CarbonMonoxideGasMix2Max 100.0

namespace app::core
{
class Settings
{
private:
    const QString settingsFile = "settings.ini";

    float toFloat(QString string);
    QString toString(float value);

public:
    float MethaneThreshold1;
    float MethaneThreshold2;
    float MethaneOverload;
    float CarbonMonoxideThreshold1;
    float CarbonMonoxideThreshold2;
    float CarbonMonoxideOverload;
    float MethaneGasMix1;
    float MethaneGasMix2;
    float MethaneGasMix3;
    float CarbonMonoxideGasMix1;
    float CarbonMonoxideGasMix2;
    QString PortName;
    bool LegacyProtocolEnabled = true;
    bool SignalStatsEnabled = true;

    Settings();
    bool loadSettings();
    void saveSettings();
};
} // namespace app::core

#endif // SETTINGS_H

