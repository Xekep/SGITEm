#include "protocol/protocolsessionstate.h"

namespace protocol
{
void ProtocolSessionState::ResetForOpen()
{
    notConnected = false;
    modernRequested = true;
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::ResetForClose()
{
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::ResetForDisconnect()
{
    notConnected = true;
    modernRequested = false;
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::StartConnect()
{
    notConnected = false;
    modernRequested = true;
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = true;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::MarkModernConnected()
{
    notConnected = false;
    modernRequested = true;
    modernConnected = true;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::MarkLegacyConnected()
{
    notConnected = false;
    modernRequested = false;
    modernConnected = false;
    legacyConnected = true;
    connectInProgress = false;
    legacyProbeInProgress = false;
}

void ProtocolSessionState::MarkModernReadFailure()
{
    modernConnected = false;
    legacyConnected = false;
}

void ProtocolSessionState::MarkLegacyReadFailure()
{
    if (!modernConnected)
    {
        legacyConnected = false;
        notConnected = true;
    }
}

void ProtocolSessionState::BeginLegacyProbe()
{
    modernRequested = false;
    modernConnected = false;
    legacyConnected = false;
    notConnected = false;
    connectInProgress = true;
    legacyProbeInProgress = true;
}

void ProtocolSessionState::FinishLegacyProbe(bool decoded)
{
    if (decoded)
    {
        MarkLegacyConnected();
        return;
    }

    modernRequested = false;
    modernConnected = false;
    legacyConnected = false;
    connectInProgress = false;
    legacyProbeInProgress = false;
    notConnected = true;
}

ProtocolSessionState::ModernFailureAction
ProtocolSessionState::HandleModernFailure(bool readProbeActiveModern,
                                          bool autoReconnect,
                                          bool legacyFallbackEnabled)
{
    if (!connectInProgress && readProbeActiveModern)
    {
        MarkModernReadFailure();
        return ModernFailureAction::AdvanceReadProbe;
    }

    if (connectInProgress && modernRequested && legacyFallbackEnabled)
    {
        BeginLegacyProbe();
        return ModernFailureAction::StartLegacyProbe;
    }

    modernConnected = false;
    connectInProgress = false;

    if (legacyConnected)
    {
        notConnected = false;
        return ModernFailureAction::KeepLegacyConnection;
    }

    notConnected = true;
    if (autoReconnect && modernRequested)
        return ModernFailureAction::RetryModernHandshake;

    return ModernFailureAction::FinishDisconnected;
}

bool ProtocolSessionState::ShouldIgnoreLegacyRead(bool readProbeActiveLegacy) const
{
    return !legacyProbeInProgress && !readProbeActiveLegacy;
}

bool ProtocolSessionState::NotConnected() const
{
    return notConnected;
}

bool ProtocolSessionState::ModernRequested() const
{
    return modernRequested;
}

bool ProtocolSessionState::ModernConnected() const
{
    return modernConnected;
}

bool ProtocolSessionState::LegacyConnected() const
{
    return legacyConnected;
}

bool ProtocolSessionState::ConnectInProgress() const
{
    return connectInProgress;
}

bool ProtocolSessionState::LegacyProbeInProgress() const
{
    return legacyProbeInProgress;
}

bool ProtocolSessionState::Connected() const
{
    return !notConnected && (modernConnected || legacyConnected);
}

device::ActiveProtocol ProtocolSessionState::ActiveProtocol() const
{
    if (modernConnected)
        return device::ActiveProtocol::Modern;
    if (legacyConnected)
        return device::ActiveProtocol::Legacy;
    return device::ActiveProtocol::Unknown;
}
} // namespace protocol
