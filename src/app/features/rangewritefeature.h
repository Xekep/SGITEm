#ifndef APP_FEATURES_RANGEWRITEFEATURE_H
#define APP_FEATURES_RANGEWRITEFEATURE_H

#include <functional>
#include <memory>
#include <vector>

#include <QString>
#include <QVector>

#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"
#include "device/devicesnapshot.h"
#include "device/protocolinfo.h"
#include "protocol/model/sgitempayload.h"
#include "domain/fixed.h"
#include "app/presentation/presenters/writeoperationspresenter.h"

namespace app::presentation::presenters
{
class CalibrationWritePresenter;
class ResetPresenter;
}

namespace app::features
{
class RangeWriteFeature
{
public:
    struct Context
    {
        app::workflow::Mode mode = app::workflow::Mode::NOP;
        int baseAddr = 0;
        app::workflow::WorkflowController* workflow = nullptr;
        const QVector<int>* excluded = nullptr;
        int deviceCount = 0;
        int activePollDeviceCount = 0;
        int currentGasMix = 0;
        uint orgId = 0;
        int tempValue = 0;
        int defaultLife = 0;
        int resetCalibrationDrainTicks = 0;

        std::function<void()> refreshActionButtonsState;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<domain::DeviceState(int)> getState;
        std::function<int(int)> getGasType;
        std::function<device::WriteScope(int)> tempCorrWriteScope;
        std::function<QString(int)> protocolNameAt;
        std::function<void(int, int)> connectDevice;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> getResult;
        std::function<device::DeviceSnapshot(int)> getSnapshot;
        std::function<void(int, int8_t)> setTempCorr;
        std::function<std::vector<numeric::fixed>(int)> gasMixValuesForSensor;
        std::function<void(int, numeric::fixed, uint)> setGasMix1;
        std::function<void(int, numeric::fixed, uint)> setGasMix2;
        std::function<void(int, numeric::fixed, uint)> setGasMix3;
        std::function<void(int)> resetCounters;
        std::function<void(int, const domain::PrimarySettings&)> setPrimarySettings;
        std::function<void(int)> disconnectSession;
        std::function<void(int)> resetCalibration;
        std::function<bool()> isBusIdle;
        std::function<void(bool)> verifyData;
        std::function<void(int)> markPollingRowStale;
        std::function<void()> preservePollingRowVisuals;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void()> refreshActionButtons;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
        std::function<void(const QString&)> setPendingStatus;
        std::function<void(int)> onResetDevice;
        std::function<void()> onResetAllDevices;
    };

    void ResetBatchState(app::workflow::WorkflowController& workflow);
    QVector<int>& CalibrationTargetRows();
    const QVector<int>& CalibrationTargetRows() const;

    void Tick(Context& context,
              app::presentation::presenters::WriteOperationsPresenter& writeOperationsPresenter,
              app::presentation::presenters::CalibrationWritePresenter& calibrationWritePresenter,
              app::presentation::presenters::ResetPresenter& resetPresenter);

private:
    bool PrepareSingleDeviceWrite(Context& context, bool requireExclusiveWindow) const;
    app::presentation::presenters::WriteOperationsPresenter::SingleDeviceWriteContext
    MakeSingleDeviceWriteContext(Context& context) const;

    void HandleWriteTempData(Context& context,
                             app::presentation::presenters::WriteOperationsPresenter& writeOperationsPresenter,
                             int baseAddr) const;
    void HandleWriteCalib(Context& context,
                          app::presentation::presenters::CalibrationWritePresenter& calibrationWritePresenter) const;
    void HandleWriteCalibAll(Context& context,
                             app::presentation::presenters::CalibrationWritePresenter& calibrationWritePresenter,
                             int baseAddr);
    void HandleResetCalibration(Context& context,
                                app::presentation::presenters::ResetPresenter& resetPresenter) const;
    void HandleResetCounters(Context& context,
                             app::presentation::presenters::WriteOperationsPresenter& writeOperationsPresenter) const;
    void HandleResetSensorResource(Context& context,
                             app::presentation::presenters::WriteOperationsPresenter& writeOperationsPresenter) const;
    void HandleWaitWriteOk(Context& context,
                           app::presentation::presenters::WriteOperationsPresenter& writeOperationsPresenter) const;

private:
    QVector<int> calibrationTargetRowsInProgress_;
};
} // namespace app::features

#endif // APP_FEATURES_RANGEWRITEFEATURE_H

