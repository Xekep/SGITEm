#ifndef APP_UI_WINDOWS_ADDRESSCONTROLPANEL_H
#define APP_UI_WINDOWS_ADDRESSCONTROLPANEL_H

#include <functional>

class QLabel;
class QPushButton;
class QShortcut;
class QSpinBox;
class QStackedWidget;
class QTabWidget;
class QWidget;
class QHBoxLayout;

namespace app::ui
{
class AddressControlPanel
{
public:
    struct Callbacks
    {
        std::function<void(int)> onSettingsAddressChanged;
        std::function<void(int)> onPollCountChanged;
        std::function<void()> onShiftLeft;
        std::function<void()> onShiftRight;
    };

    struct State
    {
        int currentTabIndex = 0;
        int settingsTabIndex = 0;
        int workTabIndex = 1;
        int calibrationTabIndex = 2;
        int settingsAddress = 0;
        int pollCount = 1;
        int maxPollCount = 1;
        int pollBase = 1;
        int pollEnd = 1;
        bool canShiftLeft = false;
        bool canShiftRight = false;
    };

    void Setup(QTabWidget* tabWidgetHost, const Callbacks& callbacks);
    void Refresh(const State& state);
    void StepSettingsAddressByShortcut(int delta);

private:
    void UpdateSettingsPlaceholderWidth();
    void StepSettingsAddress(int delta);
    void StepPollCount(int delta);

    QWidget* panel_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QHBoxLayout* settingsLayout_ = nullptr;
    QLabel* settingsLabel_ = nullptr;
    QLabel* pollLabel_ = nullptr;
    QSpinBox* settingsSpin_ = nullptr;
    QSpinBox* pollSpin_ = nullptr;
    QPushButton* settingsLeftButton_ = nullptr;
    QPushButton* settingsRightButton_ = nullptr;
    QPushButton* pollCountLeftButton_ = nullptr;
    QPushButton* pollCountRightButton_ = nullptr;
    QWidget* settingsTrailingPlaceholder_ = nullptr;
    QWidget* pollRangeGroup_ = nullptr;
    QLabel* rangeLabel_ = nullptr;
    QPushButton* leftButton_ = nullptr;
    QPushButton* rightButton_ = nullptr;
    QShortcut* previousSettingsAddressShortcut_ = nullptr;
    QShortcut* nextSettingsAddressShortcut_ = nullptr;
    bool syncInProgress_ = false;
    bool settingsModeActive_ = false;
};
} // namespace app::ui

#endif // APP_UI_WINDOWS_ADDRESSCONTROLPANEL_H
