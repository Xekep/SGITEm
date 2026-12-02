#include "app/features/primarysettings/primarysettingswriteflow.h"

#include <utility>

namespace app::features::primarysettings
{
namespace
{
constexpr int kWriteWaitTicks = 400;
constexpr int kPreparationWaitTicks = 80;
constexpr int kUnknownResultGraceTicks = 3;
constexpr qint64 kFreshReadAgeMs = 150;

bool hasFreshRead(const device::DeviceSnapshot& snapshot, int address, qint64 nowMs)
{
    const auto readTime = snapshot.lastSuccessfulReadMonotonicMs;
    return address > 0 && snapshot.state.NoError && snapshot.data && snapshot.data->Nnum == address &&
           readTime > 0 && readTime <= nowMs && nowMs - readTime <= kFreshReadAgeMs;
}
}

bool PrimarySettingsWriteFlow::Queue(Request request)
{
    if (operation_ || request.operationId <= 0 || request.address < 0 || request.address > 247)
        return false;
    operation_ = Operation{std::move(request)};
    return true;
}

const PrimarySettingsWriteFlow::Request* PrimarySettingsWriteFlow::PendingRequest() const
{
    return operation_ ? &operation_->request : nullptr;
}

bool PrimarySettingsWriteFlow::Started() const
{
    return operation_ && operation_->phase != Phase::Connect;
}

PrimarySettingsWriteFlow::Update PrimarySettingsWriteFlow::Tick(const device::DeviceSnapshot& snapshot, qint64 nowMs)
{
    if (!operation_)
        return {};

    auto& operation = *operation_;
    if (operation.phase == Phase::Connect)
    {
        operation.phase = Phase::WaitForConnection;
        return {Command::Connect, Status::Connecting, {}};
    }

    const bool awaitingWrite = operation.phase == Phase::WaitForWrite ||
                               operation.phase == Phase::WaitForTemperatureCompensation;
    if (snapshot.state.Busy)
    {
        if (++operation.waitTicks > (awaitingWrite ? kWriteWaitTicks : kPreparationWaitTicks))
            return Finish(domain::DeviceOpResult::Timeout, Command::Disconnect);
        return {};
    }

    if (awaitingWrite)
    {
        const auto result = snapshot.state.lastWriteResult;
        if (result == domain::DeviceOpResult::Unknown && operation.waitTicks < kUnknownResultGraceTicks)
        {
            ++operation.waitTicks;
            return {};
        }
        if (result != domain::DeviceOpResult::Success)
            return Finish(result == domain::DeviceOpResult::Unknown ? domain::DeviceOpResult::TransportError : result);

        const auto& request = operation.request;
        if (request.address > 0 && request.settings.Nnum != 0 && request.settings.Nnum != request.address)
            return Finish(result, Command::Disconnect);

        if (operation.phase == Phase::WaitForWrite && request.writeTemperatureCompensation &&
            snapshot.capabilities.supportsTempCompWrite && snapshot.data &&
            snapshot.data->Type.SensorType == FLAG_CH4_TYPE)
        {
            operation.phase = Phase::WaitForTemperatureCompensation;
            operation.waitTicks = 0;
            return {Command::WriteTemperatureCompensation, Status::WritingTemperatureCompensation, {}};
        }
        return Finish(result);
    }

    operation.waitTicks = 0;
    const bool afterRead = operation.phase == Phase::ReadBeforeWrite;
    const int address = operation.request.address;
    const bool completedRead = snapshot.state.NoError && snapshot.data &&
                               snapshot.lastSuccessfulReadMonotonicMs > operation.previousReadMs &&
                               (address == 0 || snapshot.data->Nnum == address ||
                                (snapshot.isDeprecatedProtocol && snapshot.data->Nnum == 0));
    if (snapshot.state.Connected && (afterRead ? completedRead : hasFreshRead(snapshot, address, nowMs)))
    {
        operation.phase = Phase::WaitForWrite;
        return {Command::WriteSettings, Status::None, {}};
    }

    if (!afterRead && snapshot.state.Connected)
    {
        operation.phase = Phase::ReadBeforeWrite;
        operation.previousReadMs = snapshot.lastSuccessfulReadMonotonicMs;
        return {Command::Read, Status::Connected, {}};
    }

    if (!operation.retriedRead && (!afterRead || snapshot.state.Connected))
    {
        operation.retriedRead = true;
        operation.phase = Phase::ReadBeforeWrite;
        operation.previousReadMs = snapshot.lastSuccessfulReadMonotonicMs;
        return {Command::Read, afterRead ? Status::None : Status::CheckingProtocol, {}};
    }

    return Finish(domain::DeviceOpResult::TransportError);
}

std::optional<PrimarySettingsWriteFlow::Completion> PrimarySettingsWriteFlow::Cancel(domain::DeviceOpResult result)
{
    if (!operation_)
        return std::nullopt;
    const Completion completion{operation_->request.operationId, result};
    operation_.reset();
    return completion;
}

PrimarySettingsWriteFlow::Update PrimarySettingsWriteFlow::Finish(domain::DeviceOpResult result, Command command)
{
    return {command, Status::None, Cancel(result)};
}
} // namespace app::features::primarysettings
