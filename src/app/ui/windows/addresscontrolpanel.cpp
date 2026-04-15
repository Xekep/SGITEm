#include "app/ui/windows/addresscontrolpanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QWidget>
#include <QFontMetrics>

#include "app/core/utf8text.h"

namespace app::ui
{
namespace
{
void configureStepButton(QPushButton* button)
{
    if (button == nullptr)
        return;
    button->setFixedWidth(28);
    button->setAutoDefault(false);
    button->setDefault(false);
}

void configureThreeDigitSpin(QSpinBox* spin, const QPushButton* referenceButton)
{
    if (spin == nullptr)
        return;

    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setAlignment(Qt::AlignCenter);
    const int threeDigitsWidth = QFontMetrics(spin->font()).horizontalAdvance(QStringLiteral("999"));
    spin->setFixedWidth(std::max(58, threeDigitsWidth + 24));
    if (referenceButton != nullptr)
        spin->setFixedHeight(referenceButton->sizeHint().height());
}

QString settingsAddressText()
{
    return app::core::utf8::u8s(u8"Адрес настраиваемого прибора:");
}

QString pollCountText()
{
    return app::core::utf8::u8s(u8"Кол-во опрашиваемых:");
}

QString pollRangeText(int pollBase, int pollEnd)
{
    return app::core::utf8::u8s(u8"Диапазон опроса: %1-%2").arg(pollBase).arg(pollEnd);
}

QString currentRangeToolTip(int pollBase, int pollEnd)
{
    return app::core::utf8::u8s(u8"Текущий диапазон: %1-%2").arg(pollBase).arg(pollEnd);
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
    settingsLabel_ = new QLabel(settingsAddressText(), settingsPage);
    settingsSpin_ = new QSpinBox(settingsPage);
    settingsSpin_->setRange(0, 247);
    settingsLeftButton_ = new QPushButton("<", settingsPage);
    settingsRightButton_ = new QPushButton(">", settingsPage);
    configureStepButton(settingsLeftButton_);
    configureStepButton(settingsRightButton_);
    configureThreeDigitSpin(settingsSpin_, settingsLeftButton_);
    settingsLayout->addWidget(settingsLabel_);
    settingsLayout->addWidget(settingsLeftButton_);
    settingsLayout->addWidget(settingsSpin_);
    settingsLayout->addWidget(settingsRightButton_);
    stack_->addWidget(settingsPage);

    auto* pollPage = new QWidget(stack_);
    auto* pollLayout = new QHBoxLayout(pollPage);
    pollLayout->setContentsMargins(0, 0, 0, 0);
    pollLayout->setSpacing(6);
    pollLabel_ = new QLabel(pollCountText(), pollPage);
    pollSpin_ = new QSpinBox(pollPage);
    pollSpin_->setRange(1, 247);
    pollSpin_->setToolTip(QString());
    pollCountLeftButton_ = new QPushButton("<", pollPage);
    pollCountRightButton_ = new QPushButton(">", pollPage);
    configureStepButton(pollCountLeftButton_);
    configureStepButton(pollCountRightButton_);
    configureThreeDigitSpin(pollSpin_, pollCountLeftButton_);
    rangeLabel_ = new QLabel(pollRangeText(1, 1), pollPage);
    leftButton_ = new QPushButton("<", pollPage);
    rightButton_ = new QPushButton(">", pollPage);
    configureStepButton(leftButton_);
    configureStepButton(rightButton_);
    pollLayout->addWidget(pollLabel_);
    pollLayout->addWidget(pollCountLeftButton_);
    pollLayout->addWidget(pollSpin_);
    pollLayout->addWidget(pollCountRightButton_);
    pollLayout->addSpacing(8);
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

    QObject::connect(settingsLeftButton_, &QPushButton::clicked, tabWidgetHost, [this]() {
        StepSettingsAddress(-1);
    });

    QObject::connect(settingsRightButton_, &QPushButton::clicked, tabWidgetHost, [this]() {
        StepSettingsAddress(1);
    });

    QObject::connect(pollCountLeftButton_, &QPushButton::clicked, tabWidgetHost, [this]() {
        StepPollCount(-1);
    });

    QObject::connect(pollCountRightButton_, &QPushButton::clicked, tabWidgetHost, [this]() {
        StepPollCount(1);
    });

    QObject::connect(leftButton_, &QPushButton::clicked, tabWidgetHost, [callbacks]() {
        if (callbacks.onShiftLeft)
            callbacks.onShiftLeft();
    });

    QObject::connect(rightButton_, &QPushButton::clicked, tabWidgetHost, [callbacks]() {
        if (callbacks.onShiftRight)
            callbacks.onShiftRight();
    });

    previousSettingsAddressShortcut_ = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Left), tabWidgetHost);
    previousSettingsAddressShortcut_->setContext(Qt::ApplicationShortcut);
    QObject::connect(previousSettingsAddressShortcut_, &QShortcut::activated, tabWidgetHost, [this]() {
        StepSettingsAddress(-1);
    });

    nextSettingsAddressShortcut_ = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Right), tabWidgetHost);
    nextSettingsAddressShortcut_->setContext(Qt::ApplicationShortcut);
    QObject::connect(nextSettingsAddressShortcut_, &QShortcut::activated, tabWidgetHost, [this]() {
        StepSettingsAddress(1);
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
    settingsModeActive_ = settingsMode;
    stack_->setCurrentIndex(settingsMode ? 0 : 1);

    if (settingsLabel_ != nullptr)
        settingsLabel_->setText(settingsAddressText());
    if (pollLabel_ != nullptr)
        pollLabel_->setText(pollCountText());

    settingsSpin_->setRange(0, 247);
    settingsSpin_->setValue(state.settingsAddress);

    pollSpin_->setRange(1, state.maxPollCount);
    pollSpin_->setValue(state.pollCount);

    rangeLabel_->setText(pollRangeText(state.pollBase, state.pollEnd));
    rangeLabel_->setToolTip(currentRangeToolTip(state.pollBase, state.pollEnd));

    const bool pollMode =
        state.currentTabIndex == state.workTabIndex || state.currentTabIndex == state.calibrationTabIndex;
    if (leftButton_ != nullptr)
        leftButton_->setEnabled(pollMode && state.canShiftLeft);
    if (rightButton_ != nullptr)
        rightButton_->setEnabled(pollMode && state.canShiftRight);
}

void AddressControlPanel::StepSettingsAddressByShortcut(int delta)
{
    StepSettingsAddress(delta);
}

void AddressControlPanel::StepSettingsAddress(int delta)
{
    if (!settingsModeActive_ || delta == 0 || settingsSpin_ == nullptr)
        return;

    const int bounded = std::clamp(settingsSpin_->value() + delta, settingsSpin_->minimum(), settingsSpin_->maximum());
    if (bounded == settingsSpin_->value())
        return;

    settingsSpin_->setValue(bounded);
}

void AddressControlPanel::StepPollCount(int delta)
{
    if (settingsModeActive_ || delta == 0 || pollSpin_ == nullptr)
        return;

    const int bounded = std::clamp(pollSpin_->value() + delta, pollSpin_->minimum(), pollSpin_->maximum());
    if (bounded == pollSpin_->value())
        return;

    pollSpin_->setValue(bounded);
}
} // namespace app::ui
