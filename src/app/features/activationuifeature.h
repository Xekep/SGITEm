#ifndef APP_FEATURES_ACTIVATIONUIFEATURE_H
#define APP_FEATURES_ACTIVATIONUIFEATURE_H

#include <functional>

#include <QWidget>

class QTabWidget;

namespace app::core
{
class Activate;
class Settings;
}

namespace app::features
{
class ActivationUiFeature
{
public:
    struct RegisteredContext
    {
        app::core::Activate& activate;
        QTabWidget* tabWidget = nullptr;
        int workTabIndex = 0;
        int settingsTabIndex = 0;
        int calibrationTabIndex = 0;
        QWidget* workTab = nullptr;
        QWidget* settingsTab = nullptr;
        QWidget* calibrationTab = nullptr;
        QWidget* sensorResourceSpinBox = nullptr;
        QWidget* sensorResourceLabel = nullptr;
        QWidget* defaultSensorResourceButton = nullptr;
        QWidget* resetCheckBox = nullptr;
        std::function<QWidget*()> createLockedCalibrationPlaceholder;
        std::function<void()> syncPrimarySettings;
        std::function<void()> verifyTempComp;
        std::function<void()> onSettingsTabChanged;
    };

    void ApplyRegisteredUi(const RegisteredContext& context) const;
    void ShowSettingsWindow(app::core::Settings* settings,
                            QWidget* parent,
                            const std::function<void()>& onClosed) const;
    void ShowAboutWindow(QWidget* parent) const;
    void ShowActivationWindow(app::core::Activate& activate, QWidget* parent) const;
};
} // namespace app::features

#endif // APP_FEATURES_ACTIVATIONUIFEATURE_H

