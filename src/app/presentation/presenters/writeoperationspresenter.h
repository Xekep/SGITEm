#ifndef WRITEOPERATIONSPRESENTER_H
#define WRITEOPERATIONSPRESENTER_H

#include <functional>
#include <vector>
#include <memory>
#include <QString>
#include <QVector>
#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"
#include "domain/sgitemdata.h"
#include "domain/fixed.h"

namespace app::ui::presenters
{
class WriteOperationsPresenter
{
public:
    struct TempWriteContext
    {
        app::workflow::WorkflowController& workflow;
        const QVector<int>& excluded;
        int calibrationDeviceCount = 0;
        int baseAddr = 0;
        int tempValue = 0;

        std::function<bool(int)> isConnected;
        std::function<bool(int)> isDeprecated;
        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<domain::SgitemData>(int)> getResult;
        std::function<void(int, int8_t)> setTempCorr;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
    };

    struct CalibWriteContext
    {
        app::workflow::WorkflowController& workflow;
        int currentGasMix = 0;
        uint orgId = 0;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<domain::SgitemData>(int)> getResult;
        std::function<std::vector<numeric::fixed>(int)> gasMixValuesForSensor;
        std::function<void(int, numeric::fixed, uint)> setGasMix1;
        std::function<void(int, numeric::fixed, uint)> setGasMix2;
        std::function<void(int, numeric::fixed, uint)> setGasMix3;
        std::function<void(bool)> verifyData;
    };

    struct CalibAllWriteContext
    {
        app::workflow::WorkflowController& workflow;
        const QVector<int>& excluded;
        const QVector<int>& targetRows;
        int calibrationDeviceCount = 0;
        int baseAddr = 0;
        int currentGasMix = 0;
        uint orgId = 0;

        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> requestData;
        std::function<std::unique_ptr<domain::SgitemData>(int)> getResult;
        std::function<std::vector<numeric::fixed>(int)> gasMixValuesForSensor;
        std::function<void(int, numeric::fixed, uint)> setGasMix1;
        std::function<void(int, numeric::fixed, uint)> setGasMix2;
        std::function<void(int, numeric::fixed, uint)> setGasMix3;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
    };

    void TickTempWrite(TempWriteContext& context) const;
    void TickCalibWrite(CalibWriteContext& context) const;
    void TickCalibAllWrite(CalibAllWriteContext& context) const;
};
} // namespace app::ui::presenters

#endif // WRITEOPERATIONSPRESENTER_H
