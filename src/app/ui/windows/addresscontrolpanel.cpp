#include "app/ui/windows/addresscontrolpanel.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QWidget>

namespace app::ui
{
namespace
{
QString trAddressPanel(const char* sourceText)
{
    return QCoreApplication::translate("AddressControlPanel", sourceText);
}
} // namespace

void AddressControlPanel::Setup(QTabWidget* tabWidgetHost, const Callbacks& callbacks)
{
    if (panel_ != nullptr || tabWidgetHost == nullptr)
        return;

    panel_ = new QWidget(tabWidgetHost);
    auto* rootLayout = new QHBoxLayout(panel_);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    stack_ = new QStackedWidget(panel_);
    rootLayout->addWidget(stack_);

    auto* settingsPage = new QWidget(stack_);
    auto* settingsLayout = new QHBoxLayout(settingsPage);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    settingsLayout->setSpacing(6);
    settingsLabel_ = new QLabel(trAddressPanel("Адрес настраиваемого прибора:"), settingsPage);
    settingsSpin_ = new QSpinBox(settingsPage);
    settingsSpin_->setRange(0, 247);
    settingsSpin_->setMinimumWidth(74);
    settingsLayout->addWidget(settingsLabel_);
    settingsLayout->addWidget(settingsSpin_);
    stack_->addWidget(settingsPage);

    auto* pollPage = new QWidget(stack_);
    auto* pollLayout = new QHBoxLayout(pollPage);
    pollLayout->setContentsMargins(0, 0, 0, 0);
    pollLayout->setSpacing(6);
    pollLabel_ = new QLabel(trAddressPanel("Кол-во опрашиваемых:"), pollPage);
    pollSpin_ = new QSpinBox(pollPage);
    pollSpin_->setRange(1, 247);
    pollSpin_->setMinimumWidth(74);
    pollSpin_->setToolTip(QString());
    rangeLabel_ = new QLabel(trAddressPanel("Диапазон опроса: 1-1"), pollPage);
    leftButton_ = new QPushButton("<", pollPage);
    rightButton_ = new QPushButton(">", pollPage);
    leftButton_->setFixedWidth(28);
    rightButton_->setFixedWidth(28);
    pollLayout->addWidget(pollLabel_);
    pollLayout->addWidget(pollSpin_);
    pollLayout->addWidget(rangeLabel_);
    pollLayout->addWidget(leftButton_);
    pollLayout->addWidget(rightButton_);
    stack_->addWidget(pollPage);

    tabWidgetHost->setCornerWidget(panel_, Qt::TopRightCorner);

    QObject::connect(settingsSpin_, &QSpinBox::valueChanged, tabWidgetHost, [this, callbacks](int value) {
        if (syncInProgress_)
            return;
        if (callbacks.onSettingsAddressChanged)
            callbacks.onSettingsAddressChanged(value);
    });

    QObject::connect(pollSpin_, &QSpinBox::valueChanged, tabWidgetHost, [this, callbacks](int value) {
        if (syncInProgress_)
            return;
        if (callbacks.onPollCountChanged)
            callbacks.onPollCountChanged(value);
    });

    QObject::connect(leftButton_, &QPushButton::clicked, tabWidgetHost, [callbacks]() {
        if (callbacks.onShiftLeft)
            callbacks.onShiftLeft();
    });

    QObject::connect(rightButton_, &QPushButton::clicked, tabWidgetHost, [callbacks]() {
        if (callbacks.onShiftRight)
            callbacks.onShiftRight();
    });
}

void AddressControlPanel::Refresh(const State& state)
{
    if (stack_ == nullptr || settingsSpin_ == nullptr || pollSpin_ == nullptr || rangeLabel_ == nullptr)
        return;

    QSignalBlocker lockSettings(settingsSpin_);
    QSignalBlocker lockPoll(pollSpin_);
    QScopedValueRollback<bool> guard(syncInProgress_, true);

    const bool settingsMode = state.currentTabIndex == state.settingsTabIndex;
    stack_->setCurrentIndex(settingsMode ? 0 : 1);

    if (settingsLabel_ != nullptr)
        settingsLabel_->setText(trAddressPanel("Адрес настраиваемого прибора:"));
    if (pollLabel_ != nullptr)
        pollLabel_->setText(trAddressPanel("Кол-во опрашиваемых:"));

    settingsSpin_->setRange(0, 247);
    settingsSpin_->setValue(state.settingsAddress);

    pollSpin_->setRange(1, state.maxPollCount);
    pollSpin_->setValue(state.pollCount);

    rangeLabel_->setText(QString(trAddressPanel("Диапазон опроса: %1-%2"))
                             .arg(state.pollBase)
                             .arg(state.pollEnd));
    rangeLabel_->setToolTip(QString(trAddressPanel("Текущий диапазон: %1-%2"))
                                .arg(state.pollBase)
                                .arg(state.pollEnd));

    const bool pollMode =
        state.currentTabIndex == state.workTabIndex || state.currentTabIndex == state.calibrationTabIndex;
    if (leftButton_ != nullptr)
        leftButton_->setEnabled(pollMode && state.canShiftLeft);
    if (rightButton_ != nullptr)
        rightButton_->setEnabled(pollMode && state.canShiftRight);
}
} // namespace app::ui
