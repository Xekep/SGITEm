#ifndef APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H
#define APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H

#include <functional>
#include <vector>

#include <QString>
#include <QVector>

#include "domain/fixed.h"
#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"

class QLabel;
class QItemSelectionModel;
class QPushButton;
class QTableWidget;

namespace app::core
{
class Settings;
}

namespace app::orchestration
{
class CalibrationOrchestrator
{
public:
    struct ActionButtonsArgs
    {
        QPushButton* calibrateButton = nullptr;
        QPushButton* temperatureCorrectionButton = nullptr;
        QItemSelectionModel* selectionModel = nullptr;
        bool hasConnectedPolledDevice = false;
        int activePollDeviceCount = 0;
        std::function<bool(int)> canCalibrateRow;
    };

    struct CalibrationBatchPlan
    {
        bool useSelectedRowsMode = false;
        QVector<int> targetRows;
        int progressTotal = 0;
        QString feedbackText;

        bool ShouldStart() const
        {
            return progressTotal > 0 && (!useSelectedRowsMode || !targetRows.isEmpty());
        }
    };

    struct TemperatureCorrectionPlan
    {
        int progressTotal = 0;
        QString feedbackText;

        bool ShouldStart() const
        {
            return progressTotal > 0;
        }
    };

    app::presentation::presenters::CalibrationWritePresenter& WritePresenter() { return writePresenter_; }

    void BindCurrentGasMixLabel(QLabel* label);
    int CurrentGasMix() const { return currentGasMix_; }
    bool IsTableValid() const { return calibrationTableValid_; }
    QString GasMixLabel(int gasMix) const;

    void SetGasMixTableValues(const app::core::Settings& settings,
                              QTableWidget* methaneTable,
                              QTableWidget* carbonMonoxideTable) const;

    void RefreshGasMixSelection(bool gasMix1Checked,
                                bool gasMix2Checked,
                                bool gasMix3Checked,
                                const std::function<void(bool)>& applyEnabledState,
                                const std::function<void()>& onStateChanged);

    std::vector<numeric::fixed> GasMixValuesForSensor(const app::core::Settings& settings, int sensorType) const;

    bool VerifyTables(app::core::Settings& settings,
                      QTableWidget* methaneTable,
                      QTableWidget* carbonMonoxideTable);
    void RefreshActionButtons(const ActionButtonsArgs& args) const;
    CalibrationBatchPlan BuildCalibrationBatchPlan(const QItemSelectionModel* selectionModel,
                                                   int activePollDeviceCount,
                                                   int calibrationDeviceCount,
                                                   const QVector<int>& excludedRows,
                                                   const std::function<bool(int)>& canCalibrateRow) const;
    TemperatureCorrectionPlan BuildTemperatureCorrectionPlan(int calibrationDeviceCount,
                                                             const QVector<int>& excludedRows) const;

private:
    void UpdateCurrentGasMixLabel();
    bool VerifyMethaneTable(app::core::Settings& settings, QTableWidget* table) const;
    bool VerifyCarbonMonoxideTable(app::core::Settings& settings, QTableWidget* table) const;

    int currentGasMix_ = 0;
    bool calibrationTableValid_ = false;
    QLabel* currentGasMixLabel_ = nullptr;
    app::presentation::presenters::CalibrationWritePresenter writePresenter_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_CALIBRATIONORCHESTRATOR_H
