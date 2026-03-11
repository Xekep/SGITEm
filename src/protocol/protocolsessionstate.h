#ifndef PROTOCOLSESSIONSTATE_H
#define PROTOCOLSESSIONSTATE_H

#include "device/protocolinfo.h"

namespace protocol
{
class ProtocolSessionState
{
public:
    enum class ModernFailureAction
    {
        None,
        AdvanceReadProbe,
        StartLegacyProbe,
        KeepLegacyConnection,
        RetryModernHandshake,
        FinishDisconnected
    };

    void ResetForOpen();
    void ResetForClose();
    void ResetForDisconnect();
    void StartConnect();
    void MarkModernConnected();
    void MarkLegacyConnected();
    void MarkModernReadFailure();
    void MarkLegacyReadFailure();
    void BeginLegacyProbe();
    void FinishLegacyProbe(bool decoded);
    ModernFailureAction HandleModernFailure(bool readProbeActiveModern,
                                            bool autoReconnect,
                                            bool legacyFallbackEnabled);
    bool ShouldIgnoreLegacyRead(bool readProbeActiveLegacy) const;
    bool NotConnected() const;
    bool ModernRequested() const;
    bool ModernConnected() const;
    bool LegacyConnected() const;
    bool ConnectInProgress() const;
    bool LegacyProbeInProgress() const;
    bool Connected() const;
    device::ActiveProtocol ActiveProtocol() const;

private:
    bool notConnected = false;
    bool modernRequested = true;
    bool modernConnected = false;
    bool legacyConnected = false;
    bool connectInProgress = false;
    bool legacyProbeInProgress = false;
};
} // namespace protocol

#endif // PROTOCOLSESSIONSTATE_H
