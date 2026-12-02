#ifndef APP_FEATURES_PRIMARYSETTINGSWRITEFLOW_H
#define APP_FEATURES_PRIMARYSETTINGSWRITEFLOW_H

#include <optional>

#include "device/devicesnapshot.h"

namespace app::features::primarysettings
{
class PrimarySettingsWriteFlow
{
public:
    struct Request
    {
        int operationId = 0;
        int address = -1;
        domain::PrimarySettings settings{};
        domain::TempComp temperatureCompensation{};
        bool writeTemperatureCompensation = false;
    };

    enum class Command { None, Connect, Read, WriteSettings, WriteTemperatureCompensation, Disconnect };
    enum class Status { None, Connecting, CheckingProtocol, Connected, WritingTemperatureCompensation };

    struct Completion
    {
        int operationId;
        domain::DeviceOpResult result;
    };

    struct Update
    {
        Command command = Command::None;
        Status status = Status::None;
        std::optional<Completion> completion;
    };

    bool Queue(Request request);
    const Request* PendingRequest() const;
    bool Started() const;
    Update Tick(const device::DeviceSnapshot& snapshot, qint64 nowMs);
    std::optional<Completion> Cancel(domain::DeviceOpResult result);

private:
    enum class Phase { Connect, WaitForConnection, ReadBeforeWrite, WaitForWrite, WaitForTemperatureCompensation };

    struct Operation
    {
        Request request;
        Phase phase = Phase::Connect;
        int waitTicks = 0;
        bool retriedRead = false;
        qint64 previousReadMs = 0;
    };

    Update Finish(domain::DeviceOpResult result, Command command = Command::None);
    std::optional<Operation> operation_;
};
} // namespace app::features::primarysettings

#endif // APP_FEATURES_PRIMARYSETTINGSWRITEFLOW_H
