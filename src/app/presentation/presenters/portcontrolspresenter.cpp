#include "app/presentation/presenters/portcontrolspresenter.h"

#include <QAction>
#include <QMessageBox>
#include <QTabWidget>

#include <utility>

#include "app/core/utf8text.h"
#include "app/features/portlifecyclefeature.h"
#include "app/presentation/controllers/statusbarcoordinator.h"

namespace app::presentation::presenters
{
PortControlsPresenter::PortControlsPresenter(Controls controls,
                                             app::presentation::controllers::StatusBarCoordinator& statusBar,
                                             Hooks hooks)
    : controls_(controls), statusBar_(statusBar), hooks_(std::move(hooks))
{
}

void PortControlsPresenter::Apply(app::features::PortEvent event, const QString& portName)
{
    using app::features::PortEvent;
    using app::core::utf8::u8s;
    switch (event)
    {
    case PortEvent::Started:
        SetPortControls(true);
        statusBar_.SetPort(portName);
        controls_.tabs.setCurrentIndex(controls_.settingsTabIndex);
        controls_.tabs.show();
        controls_.workToolbar.hide();
        hooks_.refreshSignalCells();
        hooks_.refreshAddressPanel();
        hooks_.refreshActionButtons();
        return;

    case PortEvent::Stopped:
        SetPortControls(false);
        controls_.tabs.hide();
        statusBar_.ClearPort();
        statusBar_.ClearAll();
        hooks_.refreshSignalCells();
        hooks_.refreshActionButtons();
        return;

    case PortEvent::OpenFailed:
    {
        controls_.start.setChecked(false);
        const QString message = u8s(u8"Ошибка открытия порта");
        statusBar_.SetQuery(message);
        QMessageBox::critical(controls_.tabs.window(), QString(), message, QMessageBox::Ok);
        return;
    }

    case PortEvent::ReconnectWaiting:
        statusBar_.SetQuery(u8s(u8"Ожидание COM-порта ") + portName);
        return;

    case PortEvent::Recovered:
        statusBar_.SetQuery(u8s(u8"COM-порт восстановлен: ") + portName);
        return;
    }
}

void PortControlsPresenter::SetPortControls(bool started)
{
    using app::core::utf8::u8s;
    controls_.start.setText(started ? u8s(u8"Стоп") : u8s(u8"Пуск"));
    controls_.reset.setVisible(started);
    controls_.settings.setEnabled(!started);
    controls_.activation.setEnabled(!started);
}
} // namespace app::presentation::presenters
