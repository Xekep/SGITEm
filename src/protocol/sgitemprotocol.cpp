#include "protocol/sgitemprotocol.h"
#include <QDate>
#include <algorithm>

namespace protocol
{
namespace
{
domain::DeviceOpResult mapModbusWriteResult(uint errCode, bool success)
{
    if (success && errCode == NoError)
        return domain::DeviceOpResult::Success;

    switch (errCode)
    {
    case TimeoutError:
        return domain::DeviceOpResult::Timeout;
    case CRCError:
    case ReadError:
    case WriteError:
        return domain::DeviceOpResult::ProtocolError;
    case NoError:
    default:
        return success ? domain::DeviceOpResult::Success : domain::DeviceOpResult::TransportError;
    }
}

domain::DeviceOpResult mapLegacyWriteResult(uint errCode, bool success)
{
    if (success && errCode == LegacyNoError)
        return domain::DeviceOpResult::Success;

    switch (errCode)
    {
    case LegacyTimeoutError:
        return domain::DeviceOpResult::Timeout;
    case LegacyFormatError:
        return domain::DeviceOpResult::ProtocolError;
    case LegacyNoError:
    default:
        return success ? domain::DeviceOpResult::Success : domain::DeviceOpResult::TransportError;
    }
}

} // namespace

void SgitemProtocol::FreshReadState::Reset()
{
    hasData = false;
    hasLegacyRawPayload = false;
    legacyRawPayload.clear();
    addr = 0;
    codec = nullptr;
}

SgitemProtocol::SgitemProtocol()
{
    protocolHandlers.push_back(CreateModernProtocolHandler(modbus, modernCodec));
    protocolHandlers.push_back(CreateLegacyProtocolHandler(legacy, legacyCodec));
}

SgitemProtocol::~SgitemProtocol()
{
    CloseProtocol();
}

bool SgitemProtocol::OpenProtocol(device::Port* port, bool autoReconnect)
{
    this->port = port;
    this->autoReconnect = autoReconnect;
    if (modbus.IsOpen() || !modbus.OpenProtocol(port) || !legacy.OpenProtocol(port)) return false;

    connect(&modbus, &ModbusProtocol::ReadFinished, this, &SgitemProtocol::ModbusReadFinished);
    connect(&modbus, &ModbusProtocol::WriteFinished, this, [this]() { ModbusWriteFinished(); });
    connect(&modbus, &ModbusProtocol::Connected, this, &SgitemProtocol::ModbusConnected);
    connect(&legacy, &LegacyProtocol::ReadFinished, this, &SgitemProtocol::LegacyReadFinished);
    connect(&legacy, &LegacyProtocol::WriteFinished, this, &SgitemProtocol::LegacyWriteFinished);

    sessionState.ResetForOpen();
    legacyWriteFlow.Reset(legacy);
    ResetFreshReadState();
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    ClearPendingPostWriteSlaveAddr();
    codec = &modernCodec;
    return true;
}

void SgitemProtocol::CloseProtocol()
{
    modbus.disconnect();
    modbus.CloseProtocol();
    legacy.disconnect();
    legacy.CloseProtocol();
    EndOperation();
    sessionState.ResetForClose();
    legacyWriteFlow.Reset(legacy);
    ResetFreshReadState();
    slaveAddr = 0;
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    ClearPendingPostWriteSlaveAddr();
}

bool SgitemProtocol::BeginOperation()
{
    bool expected = false;
    if (!busy.compare_exchange_strong(expected, true))
        return false;

    isBusy = true;
    return true;
}

void SgitemProtocol::EndOperation()
{
    isBusy = false;
    busy.store(false);
    readCycle.Reset();
}

std::vector<ProtocolReadCycle::Candidate> SgitemProtocol::BuildReadCandidates() const
{
    std::vector<ProtocolReadCycle::Candidate> candidates;
    candidates.reserve(protocolHandlers.size());
    for (const auto& handler : protocolHandlers)
    {
        candidates.push_back({handler.get()});
    }
    return candidates;
}

bool SgitemProtocol::StartReadCandidate(const ProtocolReadCycle::Candidate* candidate)
{
    if (candidate == nullptr || candidate->handler == nullptr)
        return false;
    candidate->handler->StartRead(slaveAddr);
    return true;
}

bool SgitemProtocol::IsActiveReadProbeModern() const
{
    return readCycle.IsActive(PrimaryProtocolHandler());
}

bool SgitemProtocol::IsActiveReadProbeLegacy() const
{
    return readCycle.IsActive(FallbackProtocolHandler());
}

const IProtocolHandler* SgitemProtocol::FindProtocolHandler(const IProtocolCodec* targetCodec) const
{
    if (targetCodec == nullptr)
        return nullptr;

    const auto it = std::find_if(protocolHandlers.begin(), protocolHandlers.end(),
                                 [targetCodec](const std::unique_ptr<IProtocolHandler>& handler) {
                                     return &handler->Codec() == targetCodec;
                                 });
    return (it != protocolHandlers.end()) ? it->get() : nullptr;
}

const IProtocolHandler* SgitemProtocol::PrimaryProtocolHandler() const
{
    const auto it = std::find_if(protocolHandlers.begin(), protocolHandlers.end(),
                                 [](const std::unique_ptr<IProtocolHandler>& handler) {
                                     return !handler->IsDeprecated();
                                 });
    return (it != protocolHandlers.end()) ? it->get() : nullptr;
}

const IProtocolHandler* SgitemProtocol::FallbackProtocolHandler() const
{
    const auto it = std::find_if(protocolHandlers.begin(), protocolHandlers.end(),
                                 [](const std::unique_ptr<IProtocolHandler>& handler) {
                                     return handler->IsDeprecated();
                                 });
    return (it != protocolHandlers.end()) ? it->get() : nullptr;
}

const IProtocolHandler* SgitemProtocol::CurrentProtocolHandler() const
{
    return FindProtocolHandler(codec);
}

const IProtocolHandler* SgitemProtocol::ResolveWriteHandler() const
{
    if (sessionState.HasFallbackConnection())
        return FallbackProtocolHandler();
    if (sessionState.HasPrimaryConnection())
        return PrimaryProtocolHandler();

    return CurrentProtocolHandler();
}

bool SgitemProtocol::BeginWriteOperation()
{
    if (!BeginOperation())
    {
        lastWriteResult = domain::DeviceOpResult::Busy;
        return false;
    }
    lastWriteResult = domain::DeviceOpResult::Unknown;
    return true;
}

bool SgitemProtocol::EnsureConnectedForWrite()
{
    const auto state = GetState();
    if (!state.NoError || !state.Connected)
    {
        ModbusWriteFinished(false);
        return false;
    }
    return true;
}

bool SgitemProtocol::EnsureLegacyWriteDataReady()
{
    if (!freshRead.hasData || freshRead.codec != &legacyCodec)
    {
        EmitWriteFailure();
        return false;
    }

    if (slaveAddr != 0)
    {
        if (freshRead.addr != slaveAddr)
        {
            EmitWriteFailure();
            return false;
        }
        // data.Nnum can intentionally differ from slaveAddr when user writes
        // a new network address to a legacy device.
    }

    if (!freshRead.hasLegacyRawPayload || freshRead.legacyRawPayload.size() != 90)
    {
        EmitWriteFailure();
        return false;
    }

    if (!legacywritehelpers::IsDecodedDataSane(data))
    {
        EmitWriteFailure();
        return false;
    }

    return true;
}

void SgitemProtocol::ResetFreshReadState()
{
    freshRead.Reset();
}

void SgitemProtocol::MarkFreshRead(const IProtocolCodec* readCodec, uint8_t addr)
{
    freshRead.hasData = true;
    freshRead.addr = addr;
    freshRead.codec = readCodec;
}

void SgitemProtocol::MarkModernReadSuccess()
{
    codec = &modernCodec;
    sessionState.MarkPrimaryConnected();
    MarkFreshRead(&modernCodec, slaveAddr);
}

void SgitemProtocol::MarkLegacyReadSuccess()
{
    codec = &legacyCodec;
    sessionState.MarkFallbackConnected();
    MarkFreshRead(&legacyCodec, slaveAddr);
}

bool SgitemProtocol::DispatchWrite(const ProtocolWriteRequest& request)
{
    const auto* handler = ResolveWriteHandler();
    if (handler == nullptr || !handler->CanExecuteWrite(request.kind))
    {
        EmitWriteFailure();
        return false;
    }

    switch (request.kind)
    {
    case ProtocolWriteKind::ConfigWrite:
        legacyWriteFlow.Prepare(LegacyWriteFlow::Operation::WriteAllData, modbus, legacy);
        break;
    case ProtocolWriteKind::TempCorrWrite:
        legacyWriteFlow.Prepare(LegacyWriteFlow::Operation::TempCorr, modbus, legacy);
        break;
    case ProtocolWriteKind::ResetCalibrationWrite:
        legacyWriteFlow.Prepare(LegacyWriteFlow::Operation::ResetCalibration, modbus, legacy);
        break;
    case ProtocolWriteKind::RegisterWrite:
    default:
        break;
    }

    handler->ExecuteWrite(request, slaveAddr);
    return true;
}

bool SgitemProtocol::DispatchConfigWrite(const writeplanner::RegisterWriteCommand& command,
                                         std::optional<uint8_t> forcedNetAddr)
{
    const auto* handler = ResolveWriteHandler();
    if (handler == nullptr)
    {
        EmitWriteFailure();
        return false;
    }

    ProtocolConfigWriteData configData;
    configData.startRegister = command.startRegister;
    configData.registerValues = command.values;

    if (handler->RequiresFullConfigPayload())
    {
        if (!EnsureLegacyWriteDataReady())
            return false;
        configData.fullPayload = BuildLegacyPayload(forcedNetAddr);
    }

    const ProtocolWriteRequest request = handler->BuildConfigWriteRequest(configData);
    return DispatchWrite(request);
}

void SgitemProtocol::EmitWriteFailure()
{
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    ClearPendingPostWriteSlaveAddr();
    lastWriteResult = domain::DeviceOpResult::Unsupported;
    EndOperation();
    emit WriteFinished(false);
}

uint8_t SgitemProtocol::EffectiveLegacyReadAddr() const
{
    return pendingPostWriteSlaveAddr.value_or(slaveAddr);
}

void SgitemProtocol::CommitPendingPostWriteSlaveAddr()
{
    if (pendingPostWriteSlaveAddr.has_value())
        slaveAddr = *pendingPostWriteSlaveAddr;
    pendingPostWriteSlaveAddr.reset();
}

void SgitemProtocol::ClearPendingPostWriteSlaveAddr()
{
    pendingPostWriteSlaveAddr.reset();
}

QByteArray SgitemProtocol::BuildLegacyPayload(std::optional<uint8_t> forcedNetAddr) const
{
    return legacywritehelpers::BuildPayload(freshRead.legacyRawPayload, data, forcedNetAddr);
}

void SgitemProtocol::ModbusReadFinished()
{
    if (readCycle.InProgress() && !IsActiveReadProbeModern())
        return;

    ProtocolReadResult readResult;
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        const auto* handler = PrimaryProtocolHandler();
        if (handler != nullptr)
            readResult = handler->FinishRead(slaveAddr, data);
    }
    const bool noerr = readResult.decoded;
    const bool preservePrimarySession =
        !noerr &&
        readCycle.InProgress() &&
        IsActiveReadProbeModern() &&
        sessionState.HasPrimaryConnection() &&
        modbus.Error() != NoError;

    if (!noerr && readCycle.InProgress() && IsActiveReadProbeModern() && !preservePrimarySession)
    {
        sessionState.MarkPrimaryReadFailure();
        if (StartReadCandidate(readCycle.StartNext()))
            return;
    }

    if (noerr)
    {
        MarkModernReadSuccess();
    }

    EndOperation();
    emit ReadFinished(noerr);
}

void SgitemProtocol::LegacyReadFinished()
{
    const uint8_t legacyReadAddr = EffectiveLegacyReadAddr();
    ProtocolReadResult readResult;
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        const auto* handler = FallbackProtocolHandler();
        if (handler != nullptr)
            readResult = handler->FinishRead(legacyReadAddr, data);

        if (readResult.decoded && !readResult.rawPayload.isEmpty())
        {
            freshRead.legacyRawPayload = readResult.rawPayload;
            freshRead.hasLegacyRawPayload = true;
        }
        else if (readResult.decoded)
        {
            freshRead.hasLegacyRawPayload = false;
            freshRead.legacyRawPayload.clear();
        }
    }
    const bool decoded = readResult.decoded;

    switch (legacyWriteFlow.HandleVerifyReadResult(decoded, legacy, this, legacyReadAddr))
    {
    case LegacyWriteFlow::VerifyResult::Succeeded:
        CommitPendingPostWriteSlaveAddr();
        MarkLegacyReadSuccess();
        lastWriteResult = domain::DeviceOpResult::Success;
        EndOperation();
        emit WriteFinished(true);
        return;
    case LegacyWriteFlow::VerifyResult::RetryScheduled:
        return;
    case LegacyWriteFlow::VerifyResult::Failed:
        ClearPendingPostWriteSlaveAddr();
        lastWriteResult = mapLegacyWriteResult(legacy.Error(), false);
        EndOperation();
        emit WriteFinished(false);
        return;
    case LegacyWriteFlow::VerifyResult::NotActive:
    default:
        break;
    }

    if (sessionState.ShouldIgnoreFallbackRead(readCycle.InProgress() && IsActiveReadProbeLegacy()))
        return;

    if (sessionState.FallbackProbeInProgress())
    {
        sessionState.FinishFallbackProbe(decoded);

        if (decoded)
        {
            MarkLegacyReadSuccess();
        }
        else
        {
            sessionState.MarkFallbackReadFailure();
        }

        EndOperation();
        emit Connected(decoded);
        return;
    }

    if (decoded)
    {
        MarkLegacyReadSuccess();
    }
    else if (readCycle.InProgress() && IsActiveReadProbeLegacy())
    {
        if (StartReadCandidate(readCycle.StartNext()))
            return;
    }
    else
    {
        sessionState.MarkFallbackReadFailure();
    }

    EndOperation();
    emit ReadFinished(decoded);
}

void SgitemProtocol::LegacyWriteFinished(bool success)
{
    if (!success && legacy.Error() == LegacyTimeoutError && !legacyWriteFlow.VerifyPending())
    {
        legacyWriteFlow.StartVerify(legacy, this, EffectiveLegacyReadAddr());
        return;
    }

    legacyWriteFlow.Reset(legacy);
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    if (success)
        CommitPendingPostWriteSlaveAddr();
    else
        ClearPendingPostWriteSlaveAddr();
    lastWriteResult = mapLegacyWriteResult(legacy.Error(), success);
    EndOperation();
    emit WriteFinished(success);
}

void SgitemProtocol::ModbusWriteFinished(bool success)
{
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    if (success && modbus.Error() == NoError)
        CommitPendingPostWriteSlaveAddr();
    else
        ClearPendingPostWriteSlaveAddr();
    lastWriteResult = mapModbusWriteResult(modbus.Error(), success);
    EndOperation();
    emit WriteFinished(modbus.Error() == NoError && success);
}

void SgitemProtocol::ModbusConnected(bool isConnected)
{
    if (!isConnected)
    {
        if (isBusy && !sessionState.ConnectInProgress() && !readCycle.InProgress())
        {
            modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
            ClearPendingPostWriteSlaveAddr();
            lastWriteResult = mapModbusWriteResult(modbus.Error(), false);
            EndOperation();
            emit WriteFinished(false);
            return;
        }

        switch (sessionState.HandlePrimaryFailure(readCycle.InProgress() && IsActiveReadProbeModern(),
                                                  autoReconnect,
                                                  legacyFallbackEnabled))
        {
        case ProtocolSessionState::PrimaryFailureAction::AdvanceReadProbe:
            if (StartReadCandidate(readCycle.StartNext()))
                return;
            break;
        case ProtocolSessionState::PrimaryFailureAction::StartFallbackProbe:
            legacy.ReadAllData(slaveAddr);
            return;
        case ProtocolSessionState::PrimaryFailureAction::KeepFallbackConnection:
            emit Connected(true);
            EndOperation();
            return;
        case ProtocolSessionState::PrimaryFailureAction::RetryPrimaryHandshake:
            modbus.Handshake(slaveAddr);
            return;
        case ProtocolSessionState::PrimaryFailureAction::FinishDisconnected:
        case ProtocolSessionState::PrimaryFailureAction::None:
        default:
            break;
        }
    }
    else
    {
        sessionState.MarkPrimaryConnected();
        codec = &modernCodec;
    }

    emit Connected(isConnected);
    EndOperation();
}

std::unique_ptr<protocol::model::SgitemData> SgitemProtocol::Result()
{
    if (!GetState().Connected)
        return nullptr;

    std::lock_guard<std::mutex> lock(dataMutex);
    return std::make_unique<protocol::model::SgitemData>(data);
}

device::DeviceSnapshot SgitemProtocol::Snapshot()
{
    device::DeviceSnapshot snapshot;
    snapshot.state = GetState();

    auto currentData = Result();
    if (currentData != nullptr)
        snapshot.data = std::make_shared<protocol::model::SgitemData>(*currentData);

    snapshot.protocol = Protocol();
    snapshot.protocolName = ProtocolName();
    snapshot.isDeprecatedProtocol = IsDeprecatedProtocol();
    snapshot.capabilities = Capabilities();
    return snapshot;
}

void SgitemProtocol::ResetDevice()
{
    if (!BeginOperation()) return;

    modbus.WriteSingle(2000, 0x55, MB_FLAG_NOENCRYPTION | MB_FLAG_NOWAITINGRESPONSE);
    Disconnect();
    emit ModbusConnected(false);
}

void SgitemProtocol::ResetDeviceBroadcast(device::Port& port)
{
    const unsigned char data[] = { 0x00, 0x06, 0x07, 0xD0, 0x00, 0x55, 0x48, 0xA9 };
    QByteArray buff = QByteArray::fromRawData((const char*)data, sizeof(data));
    port.Send(buff);
}

void SgitemProtocol::ResetCalibration()
{
   if (!BeginWriteOperation())
       return;

   const auto* handler = ResolveWriteHandler();
   if (handler == nullptr)
   {
       EmitWriteFailure();
       return;
   }

   if (handler->CanExecuteWrite(ProtocolWriteKind::RegisterWrite))
   {
       const auto command = writeplanner::MakeResetCalibrationCommand();
       ProtocolWriteRequest request;
       request.kind = ProtocolWriteKind::RegisterWrite;
       request.startRegister = command.startRegister;
       request.registerValues = command.values;
       DispatchWrite(request);
       return;
   }

   codec = &legacyCodec;
   legacywritehelpers::ClearCalibrationFields(data);
   ProtocolWriteRequest request;
   request.kind = ProtocolWriteKind::ResetCalibrationWrite;
   DispatchWrite(request);
}

void SgitemProtocol::ResetCounters()
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    writeplanner::ApplyResetCounters(data);

    const auto command = writeplanner::MakeResetCountersCommand();
    DispatchConfigWrite(command, slaveAddr);
}

void SgitemProtocol::ResetTempCorr()
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    const auto command = writeplanner::MakeResetTempCorrCommand();
    ProtocolWriteRequest request;
    request.kind = ProtocolWriteKind::RegisterWrite;
    request.startRegister = command.startRegister;
    request.registerValues = command.values;
    DispatchWrite(request);
}

void SgitemProtocol::SetTempCorr(int8_t temp)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    const auto* handler = ResolveWriteHandler();
    if (handler == nullptr)
    {
        EmitWriteFailure();
        return;
    }

    if (handler->CanExecuteWrite(ProtocolWriteKind::RegisterWrite))
    {
        const auto command = writeplanner::MakeSetTempCorrCommand(static_cast<int8_t>(data.rT), temp);
        ProtocolWriteRequest request;
        request.kind = ProtocolWriteKind::RegisterWrite;
        request.startRegister = command.startRegister;
        request.registerValues = command.values;
        DispatchWrite(request);
    }
    else if (handler->CanExecuteWrite(ProtocolWriteKind::TempCorrWrite))
    {
        // Legacy keeps absolute correction write semantics.
        writeplanner::ApplyLegacyTempCorr(data, temp);
        ProtocolWriteRequest request;
        request.kind = ProtocolWriteKind::TempCorrWrite;
        request.tempCorr = static_cast<int8_t>(data.dT);
        DispatchWrite(request);
    }
    else
        EmitWriteFailure();
}

void SgitemProtocol::SetGasMixSettings1(numeric::fixed gasMix, uint orgID)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (!writeplanner::ApplyGasMixSettings1(data, gasMix, orgID, QDate::currentDate()))
    {
        ModbusWriteFinished(false);
        return;
    }
    const auto command = writeplanner::MakeGasMixSettings1Command(data);
    DispatchConfigWrite(command, slaveAddr);
}

void SgitemProtocol::SetGasMixSettings2(numeric::fixed gasMix, uint orgID)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (!writeplanner::ApplyGasMixSettings2(data, gasMix, orgID, QDate::currentDate()))
    {
        ModbusWriteFinished(false);
        return;
    }
    const auto command = writeplanner::MakeGasMixSettings2Command(data);
    DispatchConfigWrite(command, slaveAddr);
}

void SgitemProtocol::SetGasMixSettings3(numeric::fixed gasMix, uint orgID)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    if (!writeplanner::ApplyGasMixSettings3(data, gasMix, orgID, QDate::currentDate()))
    {
        ModbusWriteFinished(false);
        return;
    }
    const auto command = writeplanner::MakeGasMixSettings3Command(data);
    DispatchConfigWrite(command, slaveAddr);
}

void SgitemProtocol::SetTempComp(const domain::TempComp& tempComp)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (data.Type.SensorType == FLAG_CO_TYPE)
    {
        ModbusWriteFinished(false);
        return;
    }

    writeplanner::ApplyTempComp(data, tempComp);
    const auto command = writeplanner::MakeTempCompCommand(data);
    ProtocolWriteRequest request;
    request.kind = ProtocolWriteKind::RegisterWrite;
    request.startRegister = command.startRegister;
    request.registerValues = command.values;
    DispatchWrite(request);
}

void SgitemProtocol::SetPrimarySettings(const domain::PrimarySettings& settings)
{
    if (!BeginWriteOperation())
        return;
    if (!EnsureConnectedForWrite())
        return;

    if (settings.Nnum != 0 && settings.Nnum != slaveAddr)
        pendingPostWriteSlaveAddr = settings.Nnum;
    else
        ClearPendingPostWriteSlaveAddr();

    modbus.SetAlternateWriteResponseSlaveAddr(pendingPostWriteSlaveAddr);

    writeplanner::ApplyPrimarySettings(data, settings);
    const auto command = writeplanner::MakePrimarySettingsCommand(data, settings);
    DispatchConfigWrite(command, pendingPostWriteSlaveAddr);
}

void SgitemProtocol::Connect(uint8_t slaveAddr)
{
    if (!BeginOperation()) return;

    this->slaveAddr = slaveAddr;
    modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
    ClearPendingPostWriteSlaveAddr();
    sessionState.StartConnect();
    legacyWriteFlow.Reset(legacy);
    ResetFreshReadState();
    modbus.Handshake(slaveAddr);
}

void SgitemProtocol::SetLegacyFallbackEnabled(bool enabled)
{
    legacyFallbackEnabled = enabled;
}

void SgitemProtocol::GetData()
{
    if (!BeginOperation()) return;
    if (!sessionState.Connected() && slaveAddr == 0)
    {
        // A disconnected session with no remembered target address must not
        // fall through into addr=0 legacy reads. That effectively behaves like
        // a broadcast read and may duplicate one responder across several rows.
        EndOperation();
        emit ReadFinished(false);
        return;
    }

    readCycle.Begin(BuildReadCandidates(),
                    CurrentProtocolHandler(),
                    sessionState.HasFallbackConnection(),
                    sessionState.HasPrimaryConnection(),
                    legacyFallbackEnabled);
    if (!StartReadCandidate(readCycle.StartFirst()))
    {
        EndOperation();
        emit ReadFinished(false);
    }
}

void SgitemProtocol::SendData(const protocol::model::SgitemData& data)
{
    if (!BeginWriteOperation())
        return;

    const auto command = writeplanner::MakeFullWriteCommand(data);
    DispatchConfigWrite(command, slaveAddr);
}

domain::DeviceState SgitemProtocol::GetState()
{
    domain::DeviceState state;

    if (sessionState.HasPrimaryConnection())
        state.NoError = (modbus.Error() == NoError);
    else if (sessionState.HasFallbackConnection())
        state.NoError = (legacy.Error() == LegacyNoError);
    else if (readCycle.InProgress() && IsActiveReadProbeModern())
        state.NoError = (modbus.Error() == NoError);
    else if (readCycle.InProgress() && IsActiveReadProbeLegacy())
        state.NoError = (legacy.Error() == LegacyNoError);
    else
        state.NoError = false;

    state.Connected = sessionState.Connected();
    state.Busy = isBusy;
    state.lastWriteResult = lastWriteResult;
    return state;
}

int SgitemProtocol::GetGasType()
{
    return data.Type.SensorType;
}

bool SgitemProtocol::IsModern()
{
    const auto* handler = CurrentProtocolHandler();
    return handler != nullptr && handler->ActiveProtocol() == device::ActiveProtocol::Modern;
}

device::ActiveProtocol SgitemProtocol::Protocol() const
{
    if (sessionState.NotConnected())
        return device::ActiveProtocol::Unknown;

    const auto* handler = CurrentProtocolHandler();
    return (handler != nullptr) ? handler->ActiveProtocol() : device::ActiveProtocol::Unknown;
}

QString SgitemProtocol::ProtocolName() const
{
    const auto* handler = CurrentProtocolHandler();
    return (handler != nullptr)
        ? handler->Name()
        : QString("UNKNOWN");
}

bool SgitemProtocol::IsDeprecatedProtocol() const
{
    const auto* handler = CurrentProtocolHandler();
    return handler != nullptr && handler->IsDeprecated();
}

device::DeviceCapabilities SgitemProtocol::Capabilities() const
{
    const auto* handler = CurrentProtocolHandler();
    return (handler != nullptr) ? handler->Capabilities() : device::DeviceCapabilities{};
}

void SgitemProtocol::Disconnect()
{
    if (modbus.IsOpen())
    {
        // Hard-stop both protocol transports for this session.
        // Without aborting timers/retries here, background modern traffic may
        // continue on the shared half-duplex bus and corrupt legacy write flows.
        modbus.Abort();
        legacy.Abort();
        EndOperation();

        sessionState.ResetForDisconnect();
        legacyWriteFlow.Reset(legacy);
        lastWriteResult = domain::DeviceOpResult::Unknown;
        ResetFreshReadState();
        modbus.SetAlternateWriteResponseSlaveAddr(std::nullopt);
        ClearPendingPostWriteSlaveAddr();
    }
}
} // namespace protocol




