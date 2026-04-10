#include "app/features/pollingstatusfeature.h"

#include <algorithm>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QStatusBar>
#include <QTimer>
#include <QToolTip>
#include <QWidget>

#include "app/core/ledindicator.h"
#include "app/presentation/controllers/statusbarcoordinator.h"

namespace app::features
{
void PollingStatusFeature::Setup(const SetupContext& context)
{
    if (context.statusBar == nullptr || IsInitialized())
        return;

    blinkIntervalMs_ = context.blinkIntervalMs;
    activityWindowMs_ = context.activityWindowMs;

    queryLabel_ = new QLabel();
    queryLabel_->setMinimumWidth(220);
    queryLabel_->setTextFormat(Qt::RichText);

    responseLabel_ = new QLabel();
    responseLabel_->setVisible(false);
    responseLabel_->setFixedWidth(0);

    portLabel_ = new QLabel();
    portLabel_->setMinimumWidth(80);

    ioWidget_ = new QWidget();
    rxIndicator_ = new app::core::LedIndicator(ioWidget_);
    txIndicator_ = new app::core::LedIndicator(ioWidget_);
    rxIndicator_->setToolTip("RX");
    txIndicator_->setToolTip("TX");
    rxIndicator_->setOnColor(QColor(46, 184, 255));
    rxIndicator_->setOffColor(QColor(context.indicatorOffGray, context.indicatorOffGray, context.indicatorOffGray));
    txIndicator_->setOnColor(QColor(255, 170, 46));
    txIndicator_->setOffColor(QColor(context.indicatorOffGray, context.indicatorOffGray, context.indicatorOffGray));
    rxIndicator_->setLedSize(context.ledSizePx);
    txIndicator_->setLedSize(context.ledSizePx);
    rxIndicator_->setFixedWidth(context.indicatorWidthPx);
    txIndicator_->setFixedWidth(context.indicatorWidthPx);
    rxIndicator_->setState(false);
    txIndicator_->setState(false);

    auto* indicatorsLayout = new QHBoxLayout(ioWidget_);
    indicatorsLayout->setContentsMargins(6, 0, 2, 0);
    indicatorsLayout->setSpacing(4);
    indicatorsLayout->addWidget(txIndicator_);
    indicatorsLayout->addWidget(rxIndicator_);
    ioWidget_->setVisible(false);

    auto* widget = new QWidget();
    auto* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(8);
    layout->addWidget(ioWidget_, 0, Qt::AlignCenter);
    layout->addWidget(queryLabel_, 0, Qt::AlignCenter);
    layout->addWidget(portLabel_, 0, Qt::AlignCenter);
    context.statusBar->addWidget(widget, 1);

    if (context.timerOwner != nullptr)
    {
        ioBlinkTimer_ = new QTimer(context.timerOwner);
        ioBlinkTimer_->setInterval(context.blinkIntervalMs);
        QObject::connect(ioBlinkTimer_, &QTimer::timeout, context.timerOwner, [this]() {
            ioBlinkPhaseOn_ = !ioBlinkPhaseOn_;
            UpdateIoIndicators();
        });
        ioBlinkTimer_->start();
    }
}

void PollingStatusFeature::Bind(const BindContext& context)
{
    if (context.coordinator == nullptr)
        return;

    context.coordinator->Bind(queryLabel_, responseLabel_, portLabel_);
}

void PollingStatusFeature::SetResponseOk()
{
    PulseRx();
}

void PollingStatusFeature::SetResponseNoReply()
{
}

void PollingStatusFeature::SetResponseNA()
{
}

void PollingStatusFeature::PulseRx()
{
    if (rxIndicator_ == nullptr)
        return;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool wasActive = IsActivityActive(rxLastActivityMs_, nowMs);
    rxLastActivityMs_ = nowMs;
    if (!wasActive)
    {
        ioBlinkPhaseOn_ = true;
        UpdateIoIndicators();
    }
}

void PollingStatusFeature::PulseTx()
{
    if (txIndicator_ == nullptr)
        return;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool wasActive = IsActivityActive(txLastActivityMs_, nowMs);
    txLastActivityMs_ = nowMs;
    if (!wasActive)
    {
        ioBlinkPhaseOn_ = true;
        UpdateIoIndicators();
    }
}

void PollingStatusFeature::SetOperationPending(app::presentation::controllers::StatusBarCoordinator& coordinator,
                                               const QString& text)
{
    coordinator.SetPending(text);
}

void PollingStatusFeature::SetPollingExchangePending(
    app::presentation::controllers::StatusBarCoordinator& coordinator,
    int absoluteAddr,
    const QString& phase)
{
    Q_UNUSED(phase);
    pollingStatusActive_ = true;
    pollingStatusCurrentAddr_ = absoluteAddr;
    if (pollingStatsStartedMs_ == 0)
        pollingStatsStartedMs_ = QDateTime::currentMSecsSinceEpoch();
    PulseTx();
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    constexpr qint64 kUiUpdateIntervalMs = 280;
    constexpr qint64 kSuccessRateWindowMs = 4000;
    constexpr int kRecentSuccessIntervals = 8;
    if (pollingStatusLastUiUpdateMs_ > 0 &&
        (nowMs - pollingStatusLastUiUpdateMs_) < kUiUpdateIntervalMs)
    {
        return;
    }

    pollingStatusLastUiUpdateMs_ = nowMs;
    while (!pollingSuccessTimestampsMs_.isEmpty() &&
           (nowMs - pollingSuccessTimestampsMs_.front()) > kSuccessRateWindowMs)
    {
        pollingSuccessTimestampsMs_.removeFirst();
    }

    if (pollingSuccessTimestampsMs_.size() >= 2)
    {
        const int sampleCount =
            std::min(static_cast<int>(pollingSuccessTimestampsMs_.size()),
                     kRecentSuccessIntervals + 1);
        const qint64 spanMs =
            pollingSuccessTimestampsMs_.back() -
            pollingSuccessTimestampsMs_.at(pollingSuccessTimestampsMs_.size() - sampleCount);
        if (spanMs > 0)
        {
            pollingStatusLastSuccessHz_ =
                (static_cast<double>(sampleCount - 1) * 1000.0) /
                static_cast<double>(spanMs);
        }
    }
    else
    {
        pollingStatusLastSuccessHz_ = 0.0;
    }

    coordinator.SetQuery(
        QStringLiteral("\u041E\u043F\u0440\u043E\u0441: %1 \u0413\u0446").arg(pollingStatusLastSuccessHz_, 0, 'f', 1));
}

void PollingStatusFeature::SetPollingExchangeResult(
    app::presentation::controllers::StatusBarCoordinator& coordinator,
    int absoluteAddr,
    bool success)
{
    pollingStatusActive_ = true;
    pollingStatusCurrentAddr_ = absoluteAddr;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (success)
    {
        if (pollingStatsStartedMs_ == 0)
            pollingStatsStartedMs_ = nowMs;
        ++pollingStatusSuccessCount_;
        pollingSuccessTimestampsMs_.append(nowMs);
    }
    else
    {
        ++pollingStatusErrCount_;
    }

    SetPollingExchangePending(coordinator, absoluteAddr, QStringLiteral("result"));
}

void PollingStatusFeature::SetPollingIdle(app::presentation::controllers::StatusBarCoordinator& coordinator,
                                          const QString& text)
{
    pollingStatusActive_ = false;
    pollingStatusCurrentAddr_ = -1;
    coordinator.SetQuery(text);
}

void PollingStatusFeature::ResetPollingStats()
{
    pollingStatusCurrentAddr_ = -1;
    pollingStatusSuccessCount_ = 0;
    pollingStatusErrCount_ = 0;
    pollingStatusLastUiUpdateMs_ = 0;
    pollingStatsStartedMs_ = 0;
    pollingSuccessTimestampsMs_.clear();
    pollingStatusLastSuccessHz_ = 0.0;
}

void PollingStatusFeature::SetIoVisible(bool visible)
{
    if (ioWidget_ == nullptr)
        return;

    ioWidget_->setVisible(visible);
    if (!visible)
    {
        if (rxIndicator_ != nullptr)
            rxIndicator_->setState(false);
        if (txIndicator_ != nullptr)
            txIndicator_->setState(false);
    }
}

void PollingStatusFeature::ResetIoIndicators()
{
    rxLastActivityMs_ = 0;
    txLastActivityMs_ = 0;
    ioBlinkPhaseOn_ = false;
    if (rxIndicator_ != nullptr)
        rxIndicator_->setState(false);
    if (txIndicator_ != nullptr)
        txIndicator_->setState(false);
}

void PollingStatusFeature::ShowActionResultToast(
    QWidget* owner,
    app::presentation::controllers::StatusBarCoordinator& coordinator,
    const QString& text,
    bool success,
    bool showTooltip)
{
    Q_UNUSED(success);
    if (owner == nullptr || queryLabel_ == nullptr)
        return;

    coordinator.SetQuery(text);
    if (showTooltip)
        QToolTip::showText(owner->mapToGlobal(owner->rect().center()), text, owner, owner->rect(), 1400);
}

bool PollingStatusFeature::IsActivityActive(qint64 lastActivityMs, qint64 nowMs) const
{
    return lastActivityMs > 0 && (nowMs - lastActivityMs) <= activityWindowMs_;
}

void PollingStatusFeature::UpdateIoIndicators()
{
    if (rxIndicator_ == nullptr || txIndicator_ == nullptr)
        return;

    if (ioWidget_ != nullptr && !ioWidget_->isVisible())
    {
        rxIndicator_->setState(false);
        txIndicator_->setState(false);
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool rxActive = IsActivityActive(rxLastActivityMs_, nowMs);
    const bool txActive = IsActivityActive(txLastActivityMs_, nowMs);

    if (!rxActive && !txActive)
        ioBlinkPhaseOn_ = false;

    rxIndicator_->setState(rxActive && ioBlinkPhaseOn_);
    txIndicator_->setState(txActive && ioBlinkPhaseOn_);
}

bool PollingStatusFeature::IsInitialized() const
{
    return queryLabel_ != nullptr || portLabel_ != nullptr || ioWidget_ != nullptr;
}
} // namespace app::features
