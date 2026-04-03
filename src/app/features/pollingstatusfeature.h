#ifndef APP_FEATURES_POLLINGSTATUSFEATURE_H
#define APP_FEATURES_POLLINGSTATUSFEATURE_H

#include <QString>
#include <QVector>

class QLabel;
class QObject;
class QStatusBar;
class QTimer;
class QWidget;

namespace app::core
{
class LedIndicator;
}

namespace app::presentation::controllers
{
class StatusBarCoordinator;
}

namespace app::features
{
class PollingStatusFeature
{
public:
    struct SetupContext
    {
        QStatusBar* statusBar = nullptr;
        QObject* timerOwner = nullptr;
        int blinkIntervalMs = 110;
        int activityWindowMs = 420;
        int ledSizePx = 10;
        int indicatorWidthPx = 14;
        int indicatorOffGray = 78;
    };

    struct BindContext
    {
        app::presentation::controllers::StatusBarCoordinator* coordinator = nullptr;
    };

    void Setup(const SetupContext& context);
    void Bind(const BindContext& context);

    void SetResponseOk();
    void SetResponseNoReply();
    void SetResponseNA();
    void PulseRx();
    void PulseTx();

    void SetOperationPending(app::presentation::controllers::StatusBarCoordinator& coordinator,
                             const QString& text);
    void SetPollingExchangePending(app::presentation::controllers::StatusBarCoordinator& coordinator,
                                   int absoluteAddr,
                                   const QString& phase);
    void SetPollingExchangeResult(app::presentation::controllers::StatusBarCoordinator& coordinator,
                                  int absoluteAddr,
                                  bool success);
    void SetPollingIdle(app::presentation::controllers::StatusBarCoordinator& coordinator,
                        const QString& text);
    void ResetPollingStats();

    void SetIoVisible(bool visible);
    void ResetIoIndicators();
    void ShowActionResultToast(QWidget* owner,
                               app::presentation::controllers::StatusBarCoordinator& coordinator,
                               const QString& text,
                               bool success,
                               bool showTooltip = true);

private:
    bool IsActivityActive(qint64 lastActivityMs, qint64 nowMs) const;
    void UpdateIoIndicators();
    bool IsInitialized() const;

private:
    QLabel* queryLabel_ = nullptr;
    QLabel* responseLabel_ = nullptr;
    QLabel* portLabel_ = nullptr;
    QWidget* ioWidget_ = nullptr;
    app::core::LedIndicator* rxIndicator_ = nullptr;
    app::core::LedIndicator* txIndicator_ = nullptr;
    QTimer* ioBlinkTimer_ = nullptr;
    qint64 rxLastActivityMs_ = 0;
    qint64 txLastActivityMs_ = 0;
    int blinkIntervalMs_ = 110;
    int activityWindowMs_ = 420;
    bool ioBlinkPhaseOn_ = false;
    int pollingStatusCurrentAddr_ = -1;
    int pollingStatusSuccessCount_ = 0;
    int pollingStatusErrCount_ = 0;
    qint64 pollingStatusLastUiUpdateMs_ = 0;
    qint64 pollingStatsStartedMs_ = 0;
    QVector<qint64> pollingSuccessTimestampsMs_;
    double pollingStatusLastSuccessHz_ = 0.0;
    bool pollingStatusActive_ = false;
};
} // namespace app::features

#endif // APP_FEATURES_POLLINGSTATUSFEATURE_H
