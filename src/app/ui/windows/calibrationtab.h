#ifndef APP_UI_TABS_CALIBRATIONTAB_H
#define APP_UI_TABS_CALIBRATIONTAB_H

#include <optional>

#include <QString>

class QLabel;
class QPoint;
class QTableWidget;

namespace Ui
{
class MainWindow;
}

namespace app::ui::tabs
{
class CalibrationTab
{
public:
    enum class FeedbackTone
    {
        Info,
        Success,
        Error
    };

    explicit CalibrationTab(Ui::MainWindow* ui);

    void SetupLayout();
    void SetActionFeedback(const QString& text, FeedbackTone tone);
    void ClearActionFeedback();

    std::optional<int> ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const;
    QTableWidget* Table() const;
    QLabel* CurrentGasMixLabel() const;

private:
    Ui::MainWindow* ui_ = nullptr;
    QLabel* currentGasMixLabel_ = nullptr;
    QLabel* actionFeedbackLabel_ = nullptr;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_CALIBRATIONTAB_H
