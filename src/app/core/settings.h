#ifndef SETTINGS_H
#define SETTINGS_H

#include <QDate>
#include <QLocale>
#include <QString>

class QWidget;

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
public:
    struct MethaneGasSettings
    {
        float threshold1 = 0.44f;
        float threshold2 = 0.88f;
        float overload = 1.4f;
        float gasMix1 = 0.25f;
        float gasMix2 = 0.51f;
        float gasMix3 = 0.94f;
    };

    struct CarbonMonoxideGasSettings
    {
        float threshold1 = 17.24f;
        float threshold2 = 86.21f;
        float overload = 200.0f;
        float gasMix1 = 12.0f;
        float gasMix2 = 93.0f;
    };

    struct GasSettings
    {
        MethaneGasSettings methane;
        CarbonMonoxideGasSettings carbonMonoxide;
    };

    struct AppSettings
    {
        QString portName;
        bool legacyProtocolEnabled = true;
        bool signalStatsEnabled = true;
    };

private:
    float toFloat(QString string);
    QString toString(float value);
    GasSettings gas_;
    AppSettings app_;

public:
    Settings();
    bool loadSettings();
    void saveSettings();
    QString settingsFilePath() const;
    void restoreMainWindowState(QWidget& window) const;
    void saveMainWindowState(const QWidget& window) const;
    static QDate loadActivationLatestDate();
    static void saveActivationLatestDate(const QDate& date);

    const GasSettings& Gas() const { return gas_; }
    GasSettings& Gas() { return gas_; }

    const AppSettings& App() const { return app_; }
    AppSettings& App() { return app_; }
};
} // namespace app::core

#endif // SETTINGS_H

