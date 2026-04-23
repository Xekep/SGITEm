#ifndef WRITEOPERATIONSPRESENTER_H
#define WRITEOPERATIONSPRESENTER_H

#include <functional>
#include <vector>
#include <memory>
#include <QString>
#include <QVector>
#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"
#include "device/devicesnapshot.h"
#include "device/protocolinfo.h"
#include "protocol/model/sgitempayload.h"
#include "domain/fixed.h"

namespace app::presentation::presenters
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
        std::function<int(int)> getGasType;
        std::function<device::WriteScope(int)> tempCorrWriteScope;
        std::function<QString(int)> protocolNameAt;
        std::function<void(int, int)> connectDevice;
        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> requestData;
        std::function<device::DeviceSnapshot(int)> getSnapshot;
        std::function<std::unique_ptr<protocol::model::SgitemData>(int)> getResult;
        std::function<void(int, int8_t)> setTempCorr;
        std::function<void(int)> disconnectSession;
        std::function<void(const QString&, bool)> onDataSent;
        std::function<void()> onEndSending;
    };

    struct SingleDeviceWriteContext
    {
        app::workflow::WorkflowController& workflow;
        uint32_t deviceAddr = 0;
        int defaultLife = 0;
        std::function<domain::DeviceState(int)> getState;
        std::function<void(int)> resetCounters;
        std::function<void(int, const domain::PrimarySettings&)> setPrimarySettings;
        std::function<void(bool)> verifyData;
        std::function<void()> releaseExclusiveWriteWindow;
        std::function<void(const QString&)> setPendingStatus;
        std::function<bool()> isBusIdle;
    };

    void TickTempWrite(TempWriteContext& context) const;
    void TickResetCounters(SingleDeviceWriteContext& context) const;
    void TickResetSensorResource(SingleDeviceWriteContext& context) const;
    void TickWaitWriteOk(SingleDeviceWriteContext& context) const;
};
} // namespace app::presentation::presenters

#endif // WRITEOPERATIONSPRESENTER_H





