#ifndef APP_PRESENTATION_CONTROLLERS_WORKMODESTOPWATCHCONTROLLER_H
#define APP_PRESENTATION_CONTROLLERS_WORKMODESTOPWATCHCONTROLLER_H

#include <unordered_map>

#include <QElapsedTimer>
#include <QString>

namespace app::presentation::controllers
{
class WorkModeStopwatchController
{
public:
    struct RowPresentation
    {
        QString text;
        bool triggered = false;
    };

    void Start();
    void Clear();
    bool IsActive() const;

    bool RegisterTriggeredIfNeeded(int absoluteAddr, bool triggeredNow);
    RowPresentation PresentRow(int absoluteAddr, bool connected, bool excluded) const;

    qint64 CurrentElapsedMs() const;
    qint64 CurrentRenderBucket() const;
    bool ShouldSkipRefresh(bool force, bool stateChanged) const;
    void MarkRendered();

private:
    static QString FormatElapsed(qint64 elapsedMs);

private:
    bool active_ = false;
    QElapsedTimer elapsed_;
    qint64 lastRenderBucket_ = -1;
    std::unordered_map<int, qint64> triggeredMs_;
};
} // namespace app::presentation::controllers

#endif // APP_PRESENTATION_CONTROLLERS_WORKMODESTOPWATCHCONTROLLER_H
