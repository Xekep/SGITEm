#include "app/orchestration/primarysettingsorchestrator.h"

#include <QElapsedTimer>
#include <utility>

#include "app/core/utf8text.h"
#include "app/features/pollingstatusfeature.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "workflow/workflowcontroller.h"

namespace app::orchestration
{
namespace
{
constexpr int kReadPollWaitTicks = 80;

QString exchangeStatus(int address, const QString& color, const QString& message)
{
    const auto target = address == 0 ? app::core::utf8::u8s(u8"Широковещательный запрос")
                                     : app::core::utf8::u8s(u8"Запрос к датчику %1").arg(address);
    return QStringLiteral("<span style=\"color:%1; font-weight:600;\">%2: %3</span>").arg(color, target, message);
}

}

PrimarySettingsOrchestrator::PrimarySettingsOrchestrator(
    app::presentation::settings::PrimarySettingsController& form,
    app::workflow::WorkflowController& workflow,
    app::presentation::controllers::OperationQueueController& queue)
    : form_(form), workflow_(workflow), queue_(queue)
{
}

void PrimarySettingsOrchestrator::BindExchange(device::IDeviceSession& session,
                                               app::features::PollingStatusFeature& pollingStatus,
                                               app::presentation::controllers::StatusBarCoordinator& statusBar,
                                               BusAccess bus)
{
    session_ = &session;
    pollingStatus_ = &pollingStatus;
    statusBar_ = &statusBar;
    releaseBus_ = std::move(bus.release);
    readFlow_.Bind(session, {
        .tabIsCurrent = [this]() { return form_.IsCurrent(); },
        .acquireBus = std::move(bus.tryAcquire),
        .releaseBus = [this]() { releaseBus_(); },
        .setReadInProgress = [this](bool active) { form_.SetReadInProgress(active); },
        .pulseTx = [this]() { pollingStatus_->PulseTx(); },
        .onFailure = [this](int address, auto reason) { HandleReadFailure(address, reason); },
        .onReadReady = [this](const auto& snapshot) { HandleReadReady(snapshot); }
    });
}

void PrimarySettingsOrchestrator::SetCompletionHandlers(WriteCompleted writeCompleted,
                                                        std::function<void()> refreshWriteAvailability)
{
    writeCompleted_ = std::move(writeCompleted);
    refreshWriteAvailability_ = std::move(refreshWriteAvailability);
}

void PrimarySettingsOrchestrator::StartRead(int targetAddress)
{
    if (!session_ || workflow_.mode() == app::workflow::Mode::WriteSettings)
        return;

    form_.ShowReadStarted(targetAddress == 0);
    readFlow_.Start(targetAddress);
}

void PrimarySettingsOrchestrator::CancelRead()
{
    if (form_.ReadInProgress() || workflow_.mode() != app::workflow::Mode::WriteSettings)
        readFlow_.Cancel();
}

bool PrimarySettingsOrchestrator::ReadInProgress() const
{
    return form_.ReadInProgress();
}

void PrimarySettingsOrchestrator::HandleReadReady(const device::DeviceSnapshot& snapshot)
{
    const auto result = form_.BuildReadResult(snapshot);
    if (!result)
        return;

    pollingStatus_->SetResponseOk();
    form_.ApplyReadResult(*result);
    if (refreshWriteAvailability_)
        refreshWriteAvailability_();
}

void PrimarySettingsOrchestrator::HandleReadFailure(
    int address, app::features::primarysettings::PrimarySettingsReadFlowFeature::Failure reason)
{
    using Failure = app::features::primarysettings::PrimarySettingsReadFlowFeature::Failure;
    form_.ShowReadFailure();
    if (reason == Failure::InvalidAddress)
    {
        statusBar_->SetQuery(app::core::utf8::u8s(
            u8"<span style=\"color:#b26a00; font-weight:600;\">Выберите сетевой адрес датчика</span>"));
    }
    else
    {
        statusBar_->SetQuery(app::core::utf8::u8s(
            u8"<span style=\"color:#b42318; font-weight:600;\">Запрос к датчику %1: обрыв</span>").arg(address));
    }
}

PrimarySettingsOrchestrator::ValidationState PrimarySettingsOrchestrator::StartWrite(const WriteRequest& request)
{
    const auto prepared = form_.PrepareWrite(request.resetRequested, request.sensorResourceValue);
    if (session_ && prepared.values && writeFlow_.Queue({
        request.operationId, request.targetAddress, prepared.values->primarySettings,
        prepared.values->tempComp, prepared.values->writeTempCompAfterPrimary
    }))
    {
        queue_.Enqueue({app::workflow::Mode::WriteSettings, {}, request.operationId});
        return prepared.validation;
    }

    if (writeCompleted_)
        writeCompleted_({request.operationId, domain::DeviceOpResult::Unsupported});
    form_.ShowWriteRejection();
    return prepared.validation;
}

void PrimarySettingsOrchestrator::TickExchange(int targetAddress)
{
    if (!session_)
        return;
    if (workflow_.mode() == app::workflow::Mode::WriteSettings)
        TickWrite(targetAddress);
    else
        TickReadPoll(targetAddress);
}

void PrimarySettingsOrchestrator::TickWrite(int targetAddress)
{
    const auto* pending = writeFlow_.PendingRequest();
    if (pending == nullptr || pending->operationId != workflow_.state.uiOperationId)
        return;

    using Flow = app::features::primarysettings::PrimarySettingsWriteFlow;
    const auto request = *pending;
    QElapsedTimer timer;
    timer.start();
    const auto update = writeFlow_.Tick(session_->Snapshot(), timer.msecsSinceReference());
    if (update.command != Flow::Command::None && update.command != Flow::Command::Disconnect)
        pollingStatus_->PulseTx();

    switch (update.command)
    {
    case Flow::Command::None: break;
    case Flow::Command::Connect: session_->Connect(static_cast<uint8_t>(request.address)); break;
    case Flow::Command::Read: session_->GetData(); break;
    case Flow::Command::WriteSettings: session_->SetPrimarySettings(request.settings); break;
    case Flow::Command::WriteTemperatureCompensation:
        session_->SetTempComp(request.temperatureCompensation);
        pollingStatus_->SetResponseNA();
        break;
    case Flow::Command::Disconnect: session_->Disconnect(); break;
    }

    if (update.status != Flow::Status::None)
    {
        QString status;
        switch (update.status)
        {
        case Flow::Status::None: break;
        case Flow::Status::Connecting:
            status = exchangeStatus(request.address, "#b26a00", app::core::utf8::u8s(u8"подключение"));
            break;
        case Flow::Status::CheckingProtocol:
            status = exchangeStatus(request.address, "#b26a00", app::core::utf8::u8s(u8"уточнение протокола"));
            break;
        case Flow::Status::Connected:
            status = exchangeStatus(request.address, "#1b8f3a", app::core::utf8::u8s(u8"подключен"));
            break;
        case Flow::Status::WritingTemperatureCompensation:
            status = app::core::utf8::u8s(u8"Запись ТК датчику %1").arg(request.address);
            break;
        }
        statusBar_->SetQuery(status);
    }

    if (update.completion)
    {
        if (update.command != Flow::Command::Disconnect && targetAddress != request.address)
            session_->Disconnect();
        PublishWriteCompletion(*update.completion);
    }
}

void PrimarySettingsOrchestrator::TickReadPoll(int targetAddress)
{
    const auto mode = workflow_.mode();
    if (mode != app::workflow::Mode::SendRequestData && mode != app::workflow::Mode::WaitResponse)
        return;

    const auto state = session_->GetState();

    if (targetAddress < 0)
    {
        if (state.Busy || state.Connected)
            session_->Disconnect();
        pollingStatus_->SetResponseNA();
        statusBar_->SetQuery(app::core::utf8::u8s(u8"<span style=\"color:#6b7280; font-weight:600;\">Выберите сетевой адрес датчика</span>"));
        readPollWaitTicks_ = 0;
        workflow_.resumePolling();
        return;
    }

    if (mode == app::workflow::Mode::WaitResponse)
    {
        if (state.Busy && ++readPollWaitTicks_ <= kReadPollWaitTicks)
            return;
        const bool readOk = !state.Busy && state.Connected && state.NoError;
        if (readOk)
            pollingStatus_->SetResponseOk();
        else
            pollingStatus_->SetResponseNoReply();
        statusBar_->SetQuery(readOk ? exchangeStatus(targetAddress, "#1b8f3a", app::core::utf8::u8s(u8"подключен"))
                                    : exchangeStatus(targetAddress, "#b26a00", app::core::utf8::u8s(u8"подключение")));
        readPollWaitTicks_ = 0;
        workflow_.resumePolling();
        return;
    }

    if (state.Busy)
        return;
    pollingStatus_->PulseTx();
    pollingStatus_->SetResponseNA();
    if (state.Connected)
    {
        session_->GetData();
        readPollWaitTicks_ = 0;
        workflow_.transitionTo(app::workflow::Mode::WaitResponse);
    }
    else
    {
        session_->Connect(static_cast<uint8_t>(targetAddress));
        statusBar_->SetQuery(exchangeStatus(targetAddress, "#b26a00", app::core::utf8::u8s(u8"подключение")));
    }
}

void PrimarySettingsOrchestrator::CancelWrite()
{
    if (const auto completion = writeFlow_.Cancel(domain::DeviceOpResult::TransportError))
    {
        queue_.Remove(completion->operationId);
        PublishWriteCompletion(*completion);
    }
}

void PrimarySettingsOrchestrator::PublishWriteCompletion(const WriteCompletion& completion)
{
    if (workflow_.mode() == app::workflow::Mode::WriteSettings && workflow_.state.uiOperationId == completion.operationId)
    {
        workflow_.takeUiOperationId();
        workflow_.resumePolling();
        releaseBus_();
    }
    if (writeCompleted_)
        writeCompleted_(completion);
}

} // namespace app::orchestration

