#include "protocol/protocolsessionstate.h"

namespace protocol
{
void ProtocolSessionState::ResetForOpen()
{
    notConnected = false;
    primaryRequested = true;
    primaryConnected = false;
    fallbackConnected = false;
    connectInProgress = false;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::ResetForClose()
{
    primaryConnected = false;
    fallbackConnected = false;
    connectInProgress = false;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::ResetForDisconnect()
{
    notConnected = true;
    primaryRequested = false;
    primaryConnected = false;
    fallbackConnected = false;
    connectInProgress = false;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::StartConnect()
{
    notConnected = false;
    primaryRequested = true;
    primaryConnected = false;
    fallbackConnected = false;
    connectInProgress = true;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::MarkPrimaryConnected()
{
    notConnected = false;
    primaryRequested = true;
    primaryConnected = true;
    fallbackConnected = false;
    connectInProgress = false;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::MarkFallbackConnected()
{
    notConnected = false;
    primaryRequested = false;
    primaryConnected = false;
    fallbackConnected = true;
    connectInProgress = false;
    fallbackProbeInProgress = false;
}

void ProtocolSessionState::MarkPrimaryReadFailure()
{
    primaryConnected = false;
    fallbackConnected = false;
}

void ProtocolSessionState::MarkFallbackReadFailure()
{
    if (!primaryConnected)
    {
        fallbackConnected = false;
        notConnected = true;
    }
}

void ProtocolSessionState::BeginFallbackProbe()
{
    primaryRequested = false;
    primaryConnected = false;
    fallbackConnected = false;
    notConnected = false;
    connectInProgress = true;
    fallbackProbeInProgress = true;
}

void ProtocolSessionState::FinishFallbackProbe(bool decoded)
{
    if (decoded)
    {
        MarkFallbackConnected();
        return;
    }

    primaryRequested = false;
    primaryConnected = false;
    fallbackConnected = false;
    connectInProgress = false;
    fallbackProbeInProgress = false;
    notConnected = true;
}

ProtocolSessionState::PrimaryFailureAction
ProtocolSessionState::HandlePrimaryFailure(bool readProbeActivePrimary,
                                           bool autoReconnect,
                                           bool fallbackEnabled)
{
    if (!connectInProgress && readProbeActivePrimary)
    {
        MarkPrimaryReadFailure();
        return PrimaryFailureAction::AdvanceReadProbe;
    }

    if (connectInProgress && primaryRequested && fallbackEnabled)
    {
        BeginFallbackProbe();
        return PrimaryFailureAction::StartFallbackProbe;
    }

    primaryConnected = false;
    connectInProgress = false;

    if (fallbackConnected)
    {
        notConnected = false;
        return PrimaryFailureAction::KeepFallbackConnection;
    }

    notConnected = true;
    if (autoReconnect && primaryRequested)
        return PrimaryFailureAction::RetryPrimaryHandshake;

    return PrimaryFailureAction::FinishDisconnected;
}

bool ProtocolSessionState::ShouldIgnoreFallbackRead(bool readProbeActiveFallback) const
{
    return !fallbackProbeInProgress && !readProbeActiveFallback;
}

bool ProtocolSessionState::NotConnected() const
{
    return notConnected;
}

bool ProtocolSessionState::PrimaryRequested() const
{
    return primaryRequested;
}

bool ProtocolSessionState::HasPrimaryConnection() const
{
    return primaryConnected;
}

bool ProtocolSessionState::HasFallbackConnection() const
{
    return fallbackConnected;
}

bool ProtocolSessionState::ConnectInProgress() const
{
    return connectInProgress;
}

bool ProtocolSessionState::FallbackProbeInProgress() const
{
    return fallbackProbeInProgress;
}

bool ProtocolSessionState::Connected() const
{
    return !notConnected && (primaryConnected || fallbackConnected);
}
} // namespace protocol
