#ifndef APP_UI_TABS_CALIBRATIONTAB_H
#define APP_UI_TABS_CALIBRATIONTAB_H

#include <optional>
#include <unordered_map>

#include "app/orchestration/calibrationorchestrator.h"

class QEvent;
class QObject;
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
    explicit CalibrationTab(Ui::MainWindow* ui);

    void SetupLayout();

    std::optional<int> ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const;
    QTableWidget* Table() const;
    QVector<int> SelectedRows() const;
    int SelectedGasMix() const;
    void SetGasMixTableValues(const app::core::Settings::GasSettings& gas);
    app::orchestration::CalibrationOrchestrator::GasMixInput ReadGasMixes() const;
    void ShowGasMixValidation(const app::orchestration::CalibrationOrchestrator::GasMixValidation& validation);
    void ApplyActionState(const app::orchestration::CalibrationOrchestrator::ActionState& state);

    bool HandleHeaderCtrlSelection(QObject* watched, QEvent* event, int activeDeviceCount);

private:
    Ui::MainWindow* ui_ = nullptr;
    bool calibrationHeaderCtrlSelectionActive_ = false;
    int calibrationHeaderCtrlStartRow_ = -1;
    int calibrationHeaderCtrlEndRow_ = -1;
    bool calibrationHeaderCtrlAppliedRange_ = false;
    bool calibrationHeaderCtrlSelectRange_ = true;
    std::unordered_map<int, bool> calibrationHeaderCtrlOriginalSelection_;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_CALIBRATIONTAB_H
