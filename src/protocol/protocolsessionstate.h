#ifndef PROTOCOLSESSIONSTATE_H
#define PROTOCOLSESSIONSTATE_H

namespace protocol
{
class ProtocolSessionState
{
public:
    enum class PrimaryFailureAction
    {
        None,
        AdvanceReadProbe,
        StartFallbackProbe,
        KeepFallbackConnection,
        RetryPrimaryHandshake,
        FinishDisconnected
    };

    void ResetForOpen();
    void ResetForClose();
    void ResetForDisconnect();
    void StartConnect();
    void MarkPrimaryConnected();
    void MarkFallbackConnected();
    void MarkPrimaryReadFailure();
    void MarkFallbackReadFailure();
    void BeginFallbackProbe();
    void FinishFallbackProbe(bool decoded);
    PrimaryFailureAction HandlePrimaryFailure(bool readProbeActivePrimary,
                                              bool autoReconnect,
                                              bool fallbackEnabled);
    bool ShouldIgnoreFallbackRead(bool readProbeActiveFallback) const;
    bool NotConnected() const;
    bool PrimaryRequested() const;
    bool HasPrimaryConnection() const;
    bool HasFallbackConnection() const;
    bool ConnectInProgress() const;
    bool FallbackProbeInProgress() const;
    bool Connected() const;

private:
    bool notConnected = false;
    bool primaryRequested = true;
    bool primaryConnected = false;
    bool fallbackConnected = false;
    bool connectInProgress = false;
    bool fallbackProbeInProgress = false;
};
} // namespace protocol

#endif // PROTOCOLSESSIONSTATE_H
