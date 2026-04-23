#include "app/features/activationuifeature.h"

#include <QTabWidget>

#include "app/core/accesskeys.h"
#include "app/core/activate.h"
#include "app/core/settings.h"
#include "app/ui/windowchrome.h"
#include "app/ui/windows/aboutwindow.h"
#include "app/ui/windows/activatewindow.h"
#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/windows/settingswindow.h"
#include "app/core/utf8text.h"

namespace app::features
{
void ActivationUiFeature::ApplyRegisteredUi(const RegisteredContext& context) const
{
    if (context.tabWidget == nullptr)
        return;

    context.tabWidget->blockSignals(true);
    context.tabWidget->clear();
    context.tabWidget->insertTab(context.workTabIndex, context.workTab, app::core::utf8::u8s(u8"Рабочий режим"));
    context.tabWidget->insertTab(context.settingsTabIndex, context.settingsTab, app::core::utf8::u8s(u8"Первичные настройки"));

    const bool hasCalibration = context.activate.HasAccess(app::core::access_keys::kCalibration);
    QWidget* calibrationWidget = hasCalibration
        ? context.calibrationTab
        : (context.createLockedCalibrationPlaceholder ? context.createLockedCalibrationPlaceholder() : new QWidget());
    context.tabWidget->insertTab(context.calibrationTabIndex, calibrationWidget, app::core::utf8::u8s(u8"Градуировка"));
    context.tabWidget->setTabEnabled(context.calibrationTabIndex, hasCalibration);

    const bool registeredUser = context.activate.IsRegistered();
    const bool hasSensorResource = context.activate.HasAccess(app::core::access_keys::kSensorResource);
    const bool hasTempComp = context.activate.HasAccess(app::core::access_keys::kTempComp);

    if (context.sensorResourceSpinBox != nullptr)
        context.sensorResourceSpinBox->setVisible(registeredUser && hasSensorResource);
    if (context.sensorResourceLabel != nullptr)
        context.sensorResourceLabel->setVisible(registeredUser && hasSensorResource);
    if (context.defaultSensorResourceButton != nullptr)
        context.defaultSensorResourceButton->setVisible(registeredUser && hasSensorResource);
    if (context.resetCheckBox != nullptr)
        context.resetCheckBox->setVisible(registeredUser && hasCalibration && hasTempComp);

    context.tabWidget->setCurrentIndex(context.settingsTabIndex);
    context.tabWidget->blockSignals(false);

    if (context.syncPrimarySettings)
        context.syncPrimarySettings();
    if (context.verifyTempComp)
        context.verifyTempComp();
    if (context.onSettingsTabChanged)
        context.onSettingsTabChanged();
}

void ActivationUiFeature::ShowSettingsWindow(app::core::Settings* settings,
                                             QWidget* parent,
                                             const std::function<void()>& onClosed) const
{
    auto* window = new app::ui::SettingsWindow(settings, parent);
    if (onClosed)
        QObject::connect(window, &QObject::destroyed, [onClosed]() { onClosed(); });
    app::ui::windowchrome::showCenteredOverParent(window, parent);
}

void ActivationUiFeature::ShowAboutWindow(QWidget* parent) const
{
    auto* about = new app::ui::AboutWindow(parent);
    app::ui::windowchrome::showCenteredOverParent(about, parent);
}

void ActivationUiFeature::ShowActivationWindow(app::core::Activate& activate, QWidget* parent) const
{
    if (activate.IsRegistered())
    {
        auto* activationWindow = new app::ui::ActivationWindow(activate, parent);
        app::ui::windowchrome::showCenteredOverParent(activationWindow, parent);
        return;
    }

    auto* activationKeyDialog = new app::ui::ActivationKeyDialog(activate, parent);
    app::ui::windowchrome::showCenteredOverParent(activationKeyDialog, parent);
}
} // namespace app::features


