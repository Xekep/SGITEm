#ifndef APP_UI_TABS_WORKMODETAB_H
#define APP_UI_TABS_WORKMODETAB_H

#include <functional>
#include <optional>

#include <QObject>
#include <QVector>

#include "app/presentation/controllers/workmodestopwatchcontroller.h"

class QHeaderView;
class QPoint;
class QRect;
class QTableWidget;
class QToolButton;

namespace Ui
{
class MainWindow;
}

namespace app::ui::tabs
{
class WorkModeTab : public QObject
{
public:
    static constexpr int kTriggerTimeColumn = 7;

    struct StopwatchRow
    {
        int absoluteAddress = -1;
        qint64 tripStartedMonotonicMs = 0;
        bool showTime = false;
        bool excluded = false;
    };

    explicit WorkModeTab(Ui::MainWindow* ui);

    void SetupLayout(std::function<void()> onStopwatchChanged = {});

    std::optional<int> ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const;
    QTableWidget* Table() const;
    void ClearStopwatch();
    QVector<int> RefreshStopwatch(const QVector<StopwatchRow>& rows, bool force);

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void SetupStopwatch();
    void ToggleStopwatch();
    void SyncStopwatchIndicator();
    QHeaderView* TableHeader() const;
    bool ShouldShowStopwatchIndicator() const;
    bool IsStopwatchSection(const QPoint& pos) const;
    void SetStopwatchHover(bool hovered);
    QRect StopwatchIndicatorRect() const;
    void UpdateStopwatchGeometry();

    Ui::MainWindow* ui_ = nullptr;
    std::function<void()> onStopwatchChanged_;
    app::presentation::controllers::WorkModeStopwatchController stopwatch_;
    QToolButton* stopwatchIndicator_ = nullptr;
    bool stopwatchPressArmed_ = false;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_WORKMODETAB_H
