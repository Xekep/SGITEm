#pragma once

#include <functional>

#include <QString>

class QAction;
class QTabWidget;
class QWidget;

namespace app::features { enum class PortEvent; }
namespace app::presentation::controllers { class StatusBarCoordinator; }

namespace app::presentation::presenters
{
class PortControlsPresenter
{
public:
    struct Controls
    {
        QAction& start;
        QAction& reset;
        QAction& settings;
        QAction& activation;
        QTabWidget& tabs;
        QWidget& workToolbar;
        int settingsTabIndex;
    };

    struct Hooks
    {
        std::function<void()> refreshSignalCells;
        std::function<void()> refreshAddressPanel;
        std::function<void()> refreshActionButtons;
    };

    PortControlsPresenter(Controls controls, app::presentation::controllers::StatusBarCoordinator& statusBar,
                          Hooks hooks);

    void Apply(app::features::PortEvent event, const QString& portName);

private:
    void SetPortControls(bool started);

    Controls controls_;
    app::presentation::controllers::StatusBarCoordinator& statusBar_;
    Hooks hooks_;
};
} // namespace app::presentation::presenters
