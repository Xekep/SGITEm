#ifndef APP_UI_PRESENTERS_CALIBRATIONWRITEPRESENTER_H
#define APP_UI_PRESENTERS_CALIBRATIONWRITEPRESENTER_H

#include <functional>
#include <memory>
#include <vector>

#include <QString>
#include <QVector>

#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"
#include "device/devicesnapshot.h"
#include "protocol/model/sgitempayload.h"
#include "domain/fixed.h"

namespace app::presentation::presenters
{
class CalibrationWritePresenter
{
public:
    struct SingleCalibrationContext
    {
        app::workflow::WorkflowController& workflow;
        int baseAddr = 0;
        int currentGasMix = 0;
        uint orgId = 0;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int, int)> connectDevice;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> getResult;
        std::function<device::DeviceSnapshot(int)> getSnapshot;
        std::function<std::vector<numeric::fixed>(int)> gasMixValuesForSensor;
        std::function<void(int, numeric::fixed, uint)> setGasMix1;
        std::function<void(int, numeric::fixed, uint)> setGasMix2;
        std::function<void(int, numeric::fixed, uint)> setGasMix3;
        std::function<void(bool)> verifyData;
    };

    struct BatchCalibrationContext
    {
        app::workflow::WorkflowController& workflow;
        const QVector<int>& excluded;
        const QVector<int>& targetRows;
        int calibrationDeviceCount = 0;
        int baseAddr = 0;
        int currentGasMix = 0;
        uint orgId = 0;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int, int)> connectDevice;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> getResult;
        std::function<device::DeviceSnapshot(int)> getSnapshot;
        std::function<std::vector<numeric::fixed>(int)> gasMixValuesForSensor;
        std::function<void(int, numeric::fixed, uint)> setGasMix1;
        std::function<void(int, numeric::fixed, uint)> setGasMix2;
        std::function<void(int, numeric::fixed, uint)> setGasMix3;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void(int)> markPollingRowStale;
        std::function<void()> onEndSending;
        std::function<bool(int)> ensureExclusiveWriteWindow;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void()> refreshActionButtonsState;
        std::function<bool()> isBusIdle;
    };

    void TickSingle(SingleCalibrationContext& context) const;
    void TickBatch(BatchCalibrationContext& context) const;
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_CALIBRATIONWRITEPRESENTER_H




