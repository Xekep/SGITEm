#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QThread>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <optional>
#include <utility>
#include <vector>
#include <cstdio>

#include "device/devicebackend.h"
#include "utils/tracelogger.h"

namespace
{
QString nowTs()
{
    return QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
}

QString traceLogPath()
{
    return utils::TraceLogger::LogPath();
}

void logInfo(const QString& text)
{
    std::fprintf(stdout, "%s\n", text.toLocal8Bit().constData());
    std::fflush(stdout);
}

void logErr(const QString& text)
{
    std::fprintf(stderr, "%s\n", text.toLocal8Bit().constData());
    std::fflush(stderr);
}

void resetTraceLog()
{
    QFile::remove(traceLogPath());
}

void pumpEvents(int ms)
{
    const qint64 end = QDateTime::currentMSecsSinceEpoch() + ms;
    while (QDateTime::currentMSecsSinceEpoch() < end)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(20);
    }
}

bool waitNotBusy(device::DeviceBackend& backend, int index, int timeoutMs)
{
    const qint64 end = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
    while (QDateTime::currentMSecsSinceEpoch() < end)
    {
        const auto state = backend.GetState(index);
        if (!state.Busy)
            return true;
        pumpEvents(20);
    }
    return false;
}

struct ProbeResult
{
    bool connected = false;
    bool noError = false;
    bool deprecated = false;
    device::ActiveProtocol protocol = device::ActiveProtocol::Unknown;
    QString protocolName = "UNKNOWN";
    std::optional<protocol::model::SgitemData> data;
};

struct PollQuality
{
    bool connected = false;
    bool noError = false;
    bool sensorBroken = false;
    bool valveBroken = false;
    bool valveDisabled = false;
    bool suspiciousValveBroken = false;
};

struct ConnectDeadlineResult
{
    bool connectedWithinDeadline = false;
    bool connectedEventually = false;
    qint64 firstConnectMs = -1;
};

struct SweepTarget
{
    QString name;
    int sessionIndex = 0;
    int addr = 0;
};

ProbeResult probeAddress(device::DeviceBackend& backend, int sessionIndex, int addr, bool legacyEnabled);
void printProbe(int addr, const ProbeResult& r);

bool runSingleLegacyBroadcastSafeWrite(device::DeviceBackend& backend,
                                       int sessionIndex,
                                       std::optional<int> targetNetAddr)
{
    logInfo(QString("%1 Single legacy broadcast safe-write smoke started").arg(nowTs()));

    backend.SetLegacyFallbackEnabled(sessionIndex, true);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(50);

    backend.ConnectDevice(sessionIndex, 0);
    const bool connectedDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto connectState = backend.GetState(sessionIndex);
    logInfo(QString("%1 connect done=%2 connected=%3 noError=%4 protocol=%5 deprecated=%6")
                .arg(nowTs())
                .arg(connectedDone)
                .arg(connectState.Connected)
                .arg(connectState.NoError)
                .arg(backend.ProtocolName(sessionIndex))
                .arg(backend.IsDeprecatedProtocol(sessionIndex)));

    backend.GetData(sessionIndex);
    const bool readDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto readState = backend.GetState(sessionIndex);
    auto beforeData = backend.Result(sessionIndex);
    logInfo(QString("%1 read done=%2 connected=%3 noError=%4")
                .arg(nowTs())
                .arg(readDone)
                .arg(readState.Connected)
                .arg(readState.NoError));

    if (beforeData == nullptr)
    {
        logErr(QString("%1 no legacy data received on broadcast read").arg(nowTs()));
        return false;
    }

    logInfo(QString("%1 before write: net=%2 sn=%3 valve=%4 live=%5")
                .arg(nowTs())
                .arg(beforeData->Nnum)
                .arg(beforeData->Snum)
                .arg(beforeData->Valv)
                .arg(beforeData->Livecnt));

    domain::PrimarySettings ps{};
    ps.Nnum = targetNetAddr.has_value()
        ? static_cast<uint8_t>(targetNetAddr.value())
        : beforeData->Nnum;
    ps.Valv = beforeData->Valv;
    ps.flags.Valve = true;

    logInfo(QString("%1 issuing safe SetPrimarySettings via broadcast: set net=%2 valve=%3")
                .arg(nowTs())
                .arg(ps.Nnum)
                .arg(ps.Valv));
    backend.SetPrimarySettings(sessionIndex, ps);
    const bool writeDone = waitNotBusy(backend, sessionIndex, 7000);
    auto writeState = backend.GetState(sessionIndex);
    if (writeDone && writeState.lastWriteResult == domain::DeviceOpResult::Unknown)
    {
        for (int i = 0; i < 20 && writeState.lastWriteResult == domain::DeviceOpResult::Unknown; ++i)
        {
            pumpEvents(25);
            writeState = backend.GetState(sessionIndex);
        }
    }
    logInfo(QString("%1 write done=%2 connected=%3 noError=%4 writeResult=%5")
                .arg(nowTs())
                .arg(writeDone)
                .arg(writeState.Connected)
                .arg(writeState.NoError)
                .arg(static_cast<int>(writeState.lastWriteResult)));

    backend.GetData(sessionIndex);
    const bool verifyDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto verifyState = backend.GetState(sessionIndex);
    auto afterData = backend.Result(sessionIndex);
    logInfo(QString("%1 verify read done=%2 connected=%3 noError=%4")
                .arg(nowTs())
                .arg(verifyDone)
                .arg(verifyState.Connected)
                .arg(verifyState.NoError));

    if (afterData != nullptr)
    {
        logInfo(QString("%1 after write: net=%2 sn=%3 valve=%4 live=%5")
                    .arg(nowTs())
                    .arg(afterData->Nnum)
                    .arg(afterData->Snum)
                    .arg(afterData->Valv)
                    .arg(afterData->Livecnt));
    }

    return writeDone &&
           writeState.lastWriteResult == domain::DeviceOpResult::Success &&
           verifyDone &&
           verifyState.Connected &&
           verifyState.NoError &&
           afterData != nullptr;
}

bool runSingleLegacyAddressSafeWrite(device::DeviceBackend& backend,
                                     int sessionIndex,
                                     std::optional<int> forcedAddr)
{
    logInfo(QString("%1 Single legacy address safe-write smoke started").arg(nowTs()));

    std::optional<int> legacyAddr = forcedAddr;
    if (!legacyAddr.has_value())
    {
        logInfo(QString("%1 Scanning addresses 1..247 for a legacy device").arg(nowTs()));
        for (int addr = 1; addr <= 247; ++addr)
        {
            const auto probe = probeAddress(backend, sessionIndex, addr, true);
            if (probe.connected && probe.deprecated)
            {
                legacyAddr = addr;
                printProbe(addr, probe);
                break;
            }
        }
    }

    if (!legacyAddr.has_value())
    {
        logErr(QString("%1 no legacy device found for addressed safe-write").arg(nowTs()));
        return false;
    }

    backend.SetLegacyFallbackEnabled(sessionIndex, true);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(50);

    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(*legacyAddr));
    const bool connectedDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto connectState = backend.GetState(sessionIndex);
    logInfo(QString("%1 connect done=%2 connected=%3 noError=%4 protocol=%5 deprecated=%6 addr=%7")
                .arg(nowTs())
                .arg(connectedDone)
                .arg(connectState.Connected)
                .arg(connectState.NoError)
                .arg(backend.ProtocolName(sessionIndex))
                .arg(backend.IsDeprecatedProtocol(sessionIndex))
                .arg(*legacyAddr));

    backend.GetData(sessionIndex);
    const bool readDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto readState = backend.GetState(sessionIndex);
    auto beforeData = backend.Result(sessionIndex);
    logInfo(QString("%1 read done=%2 connected=%3 noError=%4")
                .arg(nowTs())
                .arg(readDone)
                .arg(readState.Connected)
                .arg(readState.NoError));

    if (!readDone || !readState.Connected || !readState.NoError || !backend.IsDeprecatedProtocol(sessionIndex) ||
        beforeData == nullptr || beforeData->Nnum != *legacyAddr)
    {
        logErr(QString("%1 no legacy data received on addressed read").arg(nowTs()));
        return false;
    }

    logInfo(QString("%1 before write: net=%2 sn=%3 valve=%4 live=%5")
                .arg(nowTs())
                .arg(beforeData->Nnum)
                .arg(beforeData->Snum)
                .arg(beforeData->Valv)
                .arg(beforeData->Livecnt));

    domain::PrimarySettings ps{};
    ps.Nnum = beforeData->Nnum;
    ps.Valv = beforeData->Valv;
    ps.flags.Valve = true;

    logInfo(QString("%1 issuing safe SetPrimarySettings via address %2: keep net=%3 valve=%4")
                .arg(nowTs())
                .arg(*legacyAddr)
                .arg(ps.Nnum)
                .arg(ps.Valv));
    backend.SetPrimarySettings(sessionIndex, ps);
    const bool writeDone = waitNotBusy(backend, sessionIndex, 7000);
    auto writeState = backend.GetState(sessionIndex);
    if (writeDone && writeState.lastWriteResult == domain::DeviceOpResult::Unknown)
    {
        for (int i = 0; i < 20 && writeState.lastWriteResult == domain::DeviceOpResult::Unknown; ++i)
        {
            pumpEvents(25);
            writeState = backend.GetState(sessionIndex);
        }
    }
    logInfo(QString("%1 write done=%2 connected=%3 noError=%4 writeResult=%5")
                .arg(nowTs())
                .arg(writeDone)
                .arg(writeState.Connected)
                .arg(writeState.NoError)
                .arg(static_cast<int>(writeState.lastWriteResult)));

    backend.GetData(sessionIndex);
    const bool verifyDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto verifyState = backend.GetState(sessionIndex);
    auto afterData = backend.Result(sessionIndex);
    logInfo(QString("%1 verify read done=%2 connected=%3 noError=%4")
                .arg(nowTs())
                .arg(verifyDone)
                .arg(verifyState.Connected)
                .arg(verifyState.NoError));

    if (afterData != nullptr)
    {
        logInfo(QString("%1 after write: net=%2 sn=%3 valve=%4 live=%5")
                    .arg(nowTs())
                    .arg(afterData->Nnum)
                    .arg(afterData->Snum)
                    .arg(afterData->Valv)
                    .arg(afterData->Livecnt));
    }

    return writeDone &&
           writeState.lastWriteResult == domain::DeviceOpResult::Success &&
           verifyDone &&
           verifyState.Connected &&
           verifyState.NoError &&
           afterData != nullptr &&
           afterData->Nnum == beforeData->Nnum &&
           afterData->Snum == beforeData->Snum &&
           afterData->Valv == beforeData->Valv;
}

bool runModernResetExchangeCheck(device::DeviceBackend& backend,
                                 int sessionIndex,
                                 std::optional<int> forcedAddr)
{
    logInfo(QString("%1 Modern reset exchange check started").arg(nowTs()));

    std::optional<int> modernAddr = forcedAddr;
    const int addr = modernAddr.value_or(0);
    backend.SetLegacyFallbackEnabled(sessionIndex, true);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(50);

    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));
    const bool connectDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto connectState = backend.GetState(sessionIndex);
    logInfo(QString("%1 initial connect done=%2 connected=%3 noError=%4 protocol=%5 deprecated=%6 addr=%7")
                .arg(nowTs())
                .arg(connectDone)
                .arg(connectState.Connected)
                .arg(connectState.NoError)
                .arg(backend.ProtocolName(sessionIndex))
                .arg(backend.IsDeprecatedProtocol(sessionIndex))
                .arg(addr));

    backend.GetData(sessionIndex);
    const bool readDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto readState = backend.GetState(sessionIndex);
    const auto beforeData = backend.Result(sessionIndex);
    logInfo(QString("%1 initial read done=%2 connected=%3 noError=%4 data=%5")
                .arg(nowTs())
                .arg(readDone)
                .arg(readState.Connected)
                .arg(readState.NoError)
                .arg(beforeData != nullptr));

    if (beforeData == nullptr || !readState.Connected || !readState.NoError)
    {
        logErr(QString("%1 modern device is not stable before reset").arg(nowTs()));
        return false;
    }

    logInfo(QString("%1 issuing ResetDevice to addr=%2").arg(nowTs()).arg(addr));
    backend.ResetDevice(sessionIndex, static_cast<uint8_t>(addr));
    const bool resetDone = waitNotBusy(backend, sessionIndex, 3000);
    const auto resetState = backend.GetState(sessionIndex);
    logInfo(QString("%1 reset done=%2 connected=%3 noError=%4 writeResult=%5")
                .arg(nowTs())
                .arg(resetDone)
                .arg(resetState.Connected)
                .arg(resetState.NoError)
                .arg(static_cast<int>(resetState.lastWriteResult)));
    if (!resetDone || resetState.lastWriteResult != domain::DeviceOpResult::Sent)
        return false;

    pumpEvents(1500);

    logInfo(QString("%1 trying read without reconnect").arg(nowTs()));
    backend.GetData(sessionIndex);
    const bool readWithoutReconnectDone = waitNotBusy(backend, sessionIndex, 4000);
    const auto readWithoutReconnectState = backend.GetState(sessionIndex);
    const auto readWithoutReconnectData = backend.Result(sessionIndex);
    logInfo(QString("%1 read without reconnect done=%2 connected=%3 noError=%4 protocol=%5 data=%6")
                .arg(nowTs())
                .arg(readWithoutReconnectDone)
                .arg(readWithoutReconnectState.Connected)
                .arg(readWithoutReconnectState.NoError)
                .arg(backend.ProtocolName(sessionIndex))
                .arg(readWithoutReconnectData != nullptr));

    logInfo(QString("%1 trying reconnect after reset").arg(nowTs()));
    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));
    const bool reconnectDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto reconnectState = backend.GetState(sessionIndex);
    logInfo(QString("%1 reconnect done=%2 connected=%3 noError=%4 protocol=%5")
                .arg(nowTs())
                .arg(reconnectDone)
                .arg(reconnectState.Connected)
                .arg(reconnectState.NoError)
                .arg(backend.ProtocolName(sessionIndex)));

    backend.GetData(sessionIndex);
    const bool readAfterReconnectDone = waitNotBusy(backend, sessionIndex, 5000);
    const auto readAfterReconnectState = backend.GetState(sessionIndex);
    const auto readAfterReconnectData = backend.Result(sessionIndex);
    logInfo(QString("%1 read after reconnect done=%2 connected=%3 noError=%4 protocol=%5 data=%6")
                .arg(nowTs())
                .arg(readAfterReconnectDone)
                .arg(readAfterReconnectState.Connected)
                .arg(readAfterReconnectState.NoError)
                .arg(backend.ProtocolName(sessionIndex))
                .arg(readAfterReconnectData != nullptr));

    return readAfterReconnectState.Connected && readAfterReconnectState.NoError && readAfterReconnectData != nullptr;
}

bool runAddressedReadCheck(device::DeviceBackend& backend,
                           int sessionIndex,
                           int addr)
{
    logInfo(QString("%1 Addressed read check started for addr=%2").arg(nowTs()).arg(addr));
    const auto result = probeAddress(backend, sessionIndex, addr, true);
    printProbe(addr, result);
    logInfo(QString("%1 addressed result: connected=%2 noError=%3 protocol=%4 deprecated=%5 data=%6")
                .arg(nowTs())
                .arg(result.connected)
                .arg(result.noError)
                .arg(result.protocolName)
                .arg(result.deprecated)
                .arg(result.data.has_value()));
    return result.connected && result.noError && result.data.has_value();
}

bool runMixedReadCheck(device::DeviceBackend& backend, int modernAddr, int legacyAddr, int iterations)
{
    const auto modern = probeAddress(backend, 0, modernAddr, false);
    const auto legacy = probeAddress(backend, 1, legacyAddr, true);
    printProbe(modernAddr, modern);
    printProbe(legacyAddr, legacy);
    if (!modern.noError || modern.protocol != device::ActiveProtocol::Modern ||
        !legacy.noError || legacy.protocol != device::ActiveProtocol::Legacy)
    {
        return false;
    }

    for (int iteration = 0; iteration < iterations; ++iteration)
    {
        for (const auto& [session, address] : {std::pair{0, modernAddr}, std::pair{1, legacyAddr}})
        {
            const auto previousRead = backend.Snapshot(session).lastSuccessfulReadMonotonicMs;
            backend.GetData(session);
            const bool finished = waitNotBusy(backend, session, 2200);
            const auto snapshot = backend.Snapshot(session);
            if (!finished || !backend.IsPortOpen() || !backend.IsProtocolOpen(session) ||
                !snapshot.state.Connected || !snapshot.state.NoError ||
                snapshot.data == nullptr || snapshot.data->Nnum != address ||
                snapshot.lastSuccessfulReadMonotonicMs <= previousRead)
            {
                logErr(QString("%1 Mixed read failed round=%2 addr=%3").arg(nowTs()).arg(iteration + 1).arg(address));
                return false;
            }
        }
    }

    if (!backend.IsTransportIdle())
        pumpEvents(40);
    logInfo(QString("%1 Mixed read completed rounds=%2 portOpen=%3 idle=%4")
                .arg(nowTs()).arg(iterations).arg(backend.IsPortOpen()).arg(backend.IsTransportIdle()));
    return backend.IsPortOpen() && backend.IsTransportIdle();
}

ProbeResult probeAddress(device::DeviceBackend& backend, int sessionIndex, int addr, bool legacyEnabled)
{
    backend.SetLegacyFallbackEnabled(sessionIndex, legacyEnabled);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(30);

    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));
    waitNotBusy(backend, sessionIndex, 2200);

    ProbeResult r;
    auto st = backend.GetState(sessionIndex);
    r.connected = st.Connected;
    r.noError = st.NoError;
    if (!r.connected)
        return r;

    backend.GetData(sessionIndex);
    waitNotBusy(backend, sessionIndex, 2200);

    st = backend.GetState(sessionIndex);
    r.connected = st.Connected;
    r.noError = st.NoError;
    r.protocol = backend.Protocol(sessionIndex);
    r.protocolName = backend.ProtocolName(sessionIndex);
    r.deprecated = backend.IsDeprecatedProtocol(sessionIndex);
    auto data = backend.Result(sessionIndex);
    if (data != nullptr)
        r.data = *data;
    return r;
}

void printProbe(int addr, const ProbeResult& r)
{
    logInfo(QString("%1 addr %2 connected=%3 noError=%4 protocol=%5 deprecated=%6 net=%7 sn=%8")
                .arg(nowTs())
                .arg(addr)
                .arg(r.connected)
                .arg(r.noError)
                .arg(r.protocolName)
                .arg(r.deprecated)
                .arg(r.data.has_value() ? QString::number(r.data->Nnum) : "n/a")
                .arg(r.data.has_value() ? QString::number(r.data->Snum) : "n/a"));
}

PollQuality pollQuality(device::DeviceBackend& backend, int sessionIndex, int addr, bool legacyEnabled)
{
    backend.SetLegacyFallbackEnabled(sessionIndex, legacyEnabled);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(30);

    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));
    waitNotBusy(backend, sessionIndex, 2200);
    backend.GetData(sessionIndex);
    waitNotBusy(backend, sessionIndex, 2200);

    PollQuality q;
    const auto st = backend.GetState(sessionIndex);
    q.connected = st.Connected;
    q.noError = st.NoError;

    const auto data = backend.Result(sessionIndex);
    if (data != nullptr)
    {
        q.sensorBroken = data->iFlags.SensorBroken;
        q.valveBroken = data->iFlags.ValveBroken;
        q.valveDisabled = (data->Valv == 0);
        q.suspiciousValveBroken = q.valveBroken && q.valveDisabled;
    }

    return q;
}

bool runBroadcastSweep(device::DeviceBackend& backend,
                       const std::vector<SweepTarget>& targets,
                       int iterationsPerDelay)
{
    const std::vector<int> delaysMs = {0, 250, 500, 750, 1000, 1250, 1500, 2000, 2500, 3000, 3500, 4000};
    logInfo(QString("%1 Broadcast reset sweep started: iterations per delay=%2")
                .arg(nowTs())
                .arg(iterationsPerDelay));

    if (targets.empty())
    {
        logErr(QString("%1 Broadcast sweep failed: no targets configured").arg(nowTs()));
        return false;
    }

    int recommendedDelay = -1;
    for (const int delayMs : delaysMs)
    {
        int failures = 0;
        int suspiciousValveIterations = 0;
        int sensorBrokenIterations = 0;

        for (int i = 0; i < iterationsPerDelay; ++i)
        {
            backend.ResetDeviceBroadcast();
            pumpEvents(20);
            if (delayMs > 0)
                pumpEvents(delayMs);

            bool okAll = true;
            bool suspiciousAny = false;
            bool sensorAny = false;
            QStringList perTarget;
            for (const auto& target : targets)
            {
                const auto q = pollQuality(backend, target.sessionIndex, target.addr, true);
                const bool ok = q.connected && q.noError;
                okAll = okAll && ok;
                suspiciousAny = suspiciousAny || q.suspiciousValveBroken;
                sensorAny = sensorAny || q.sensorBroken;
                perTarget << QString("%1(ok=%2 conn=%3 noErr=%4 sb=%5 vb=%6 vd=%7)")
                                 .arg(target.name)
                                 .arg(ok)
                                 .arg(q.connected)
                                 .arg(q.noError)
                                 .arg(q.sensorBroken)
                                 .arg(q.valveBroken)
                                 .arg(q.valveDisabled);
            }

            if (!okAll || suspiciousAny || sensorAny)
                ++failures;
            if (suspiciousAny)
                ++suspiciousValveIterations;
            if (sensorAny)
                ++sensorBrokenIterations;

            logInfo(QString("%1 delay=%2ms iter=%3 %4")
                        .arg(nowTs())
                        .arg(delayMs)
                        .arg(i + 1)
                        .arg(perTarget.join(" ")));
            pumpEvents(100);
        }

        logInfo(QString("%1 delay=%2ms summary: failures=%3/%4 suspiciousValveIters=%5 sensorBrokenIters=%6")
                    .arg(nowTs())
                    .arg(delayMs)
                    .arg(failures)
                    .arg(iterationsPerDelay)
                    .arg(suspiciousValveIterations)
                    .arg(sensorBrokenIterations));

        if (recommendedDelay < 0 && failures == 0)
            recommendedDelay = delayMs;
    }

    if (recommendedDelay >= 0)
    {
        logInfo(QString("%1 Recommended minimal stable delay=%2ms")
                    .arg(nowTs())
                    .arg(recommendedDelay));
        return true;
    }

    logErr(QString("%1 No fully stable delay found in tested range").arg(nowTs()));
    return false;
}

ConnectDeadlineResult probeConnectDeadline(device::DeviceBackend& backend,
                                           int sessionIndex,
                                           int addr,
                                           int deadlineMs)
{
    backend.SetLegacyFallbackEnabled(sessionIndex, true);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(20);

    const qint64 started = QDateTime::currentMSecsSinceEpoch();
    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));

    ConnectDeadlineResult result;
    const qint64 deadlineAt = started + deadlineMs;
    while (QDateTime::currentMSecsSinceEpoch() <= deadlineAt)
    {
        const auto st = backend.GetState(sessionIndex);
        if (st.Connected)
        {
            result.connectedWithinDeadline = true;
            result.connectedEventually = true;
            result.firstConnectMs = QDateTime::currentMSecsSinceEpoch() - started;
            break;
        }
        pumpEvents(5);
    }

    waitNotBusy(backend, sessionIndex, 5000);
    const qint64 settleEnd = QDateTime::currentMSecsSinceEpoch() + 1500;
    while (QDateTime::currentMSecsSinceEpoch() < settleEnd)
    {
        const auto settled = backend.GetState(sessionIndex);
        if (settled.Connected)
        {
            if (!result.connectedEventually)
            {
                result.connectedEventually = true;
                result.firstConnectMs = QDateTime::currentMSecsSinceEpoch() - started;
            }
            break;
        }
        pumpEvents(10);
    }
    return result;
}

bool runGraceSweep(device::DeviceBackend& backend,
                   const std::vector<SweepTarget>& targets,
                   int iterationsPerGrace,
                   int pollTickMs)
{
    const std::vector<int> graceTicks = {3, 5, 8, 10, 12, 15, 18, 20, 24, 30};
    logInfo(QString("%1 Grace sweep started: iterations=%2 tick=%3ms")
                .arg(nowTs())
                .arg(iterationsPerGrace)
                .arg(pollTickMs));

    if (targets.empty())
    {
        logErr(QString("%1 Grace sweep failed: no targets configured").arg(nowTs()));
        return false;
    }

    int recommendedTicks = -1;
    for (const int ticks : graceTicks)
    {
        const int deadlineMs = ticks * pollTickMs;
        std::vector<int> failCounts(targets.size(), 0);
        std::vector<qint64> worstConnectMs(targets.size(), 0);

        for (int i = 0; i < iterationsPerGrace; ++i)
        {
            backend.ResetDeviceBroadcast();
            pumpEvents(20);

            QStringList perTarget;
            for (std::size_t ti = 0; ti < targets.size(); ++ti)
            {
                const auto& target = targets[ti];
                const auto result = probeConnectDeadline(backend,
                                                         target.sessionIndex,
                                                         target.addr,
                                                         deadlineMs);
                if (!result.connectedWithinDeadline)
                    ++failCounts[ti];

                if (result.firstConnectMs > worstConnectMs[ti])
                    worstConnectMs[ti] = result.firstConnectMs;

                perTarget << QString("%1(in=%2 ev=%3 t=%4ms)")
                                 .arg(target.name)
                                 .arg(result.connectedWithinDeadline)
                                 .arg(result.connectedEventually)
                                 .arg(result.firstConnectMs);
            }

            logInfo(QString("%1 grace=%2t(%3ms) iter=%4 %5")
                        .arg(nowTs())
                        .arg(ticks)
                        .arg(deadlineMs)
                        .arg(i + 1)
                        .arg(perTarget.join(" ")));
        }

        int totalFails = 0;
        QStringList summaryParts;
        for (std::size_t ti = 0; ti < targets.size(); ++ti)
        {
            totalFails += failCounts[ti];
            summaryParts << QString("%1(fail=%2/%3 worst=%4ms)")
                                .arg(targets[ti].name)
                                .arg(failCounts[ti])
                                .arg(iterationsPerGrace)
                                .arg(worstConnectMs[ti]);
        }

        logInfo(QString("%1 grace=%2t summary: %3")
                    .arg(nowTs())
                    .arg(ticks)
                    .arg(summaryParts.join(" ")));

        if (recommendedTicks < 0 && totalFails == 0)
            recommendedTicks = ticks;
    }

    if (recommendedTicks >= 0)
    {
        logInfo(QString("%1 Recommended minimal stable grace=%2 ticks (%3 ms)")
                    .arg(nowTs())
                    .arg(recommendedTicks)
                    .arg(recommendedTicks * pollTickMs));
        return true;
    }

    logErr(QString("%1 No stable grace found in tested range").arg(nowTs()));
    return false;
}

bool runWaitConnectCycle(device::DeviceBackend& backend,
                         int sessionIndex,
                         int addr,
                         int graceTicks,
                         int pollTickMs)
{
    backend.SetLegacyFallbackEnabled(sessionIndex, true);
    backend.DisconnectDevice(sessionIndex);
    pumpEvents(20);

    backend.ConnectDevice(sessionIndex, static_cast<uint8_t>(addr));

    int waitConnectTicks = 0;
    int probeState = 0;
    int safetySteps = 0;
    while (safetySteps++ < 500)
    {
        const auto state = backend.GetState(sessionIndex);
        if (state.Busy)
        {
            pumpEvents(pollTickMs);
            continue;
        }

        if (state.Connected)
            return true;

        ++waitConnectTicks;
        if (waitConnectTicks < graceTicks)
        {
            pumpEvents(pollTickMs);
            continue;
        }

        waitConnectTicks = 0;
        if (probeState == 0)
        {
            probeState = 1;
            backend.GetData(sessionIndex);
            waitNotBusy(backend, sessionIndex, 2500);
            const auto postProbeState = backend.GetState(sessionIndex);
            const auto postProbeData = backend.Result(sessionIndex);
            if (postProbeState.NoError && postProbeData != nullptr)
                return true;
            pumpEvents(pollTickMs);
            continue;
        }

        return false;
    }

    return false;
}

bool runWaitConnectSmoke(device::DeviceBackend& backend,
                         const std::vector<SweepTarget>& targets,
                         int iterations,
                         int graceTicks,
                         int pollTickMs,
                         int postResetDelayMs)
{
    logInfo(QString("%1 WaitConnect smoke started: iterations=%2 grace=%3t(%4ms) tick=%5ms resetDelay=%6ms")
                .arg(nowTs())
                .arg(iterations)
                .arg(graceTicks)
                .arg(graceTicks * pollTickMs)
                .arg(pollTickMs)
                .arg(postResetDelayMs));

    if (targets.empty())
    {
        logErr(QString("%1 WaitConnect smoke failed: no targets configured").arg(nowTs()));
        return false;
    }

    std::vector<int> failCounts(targets.size(), 0);
    for (int i = 0; i < iterations; ++i)
    {
        backend.ResetDeviceBroadcast();
        pumpEvents(20);
        if (postResetDelayMs > 0)
            pumpEvents(postResetDelayMs);

        QStringList perTarget;
        for (std::size_t ti = 0; ti < targets.size(); ++ti)
        {
            const auto& target = targets[ti];
            const bool ok = runWaitConnectCycle(backend,
                                                target.sessionIndex,
                                                target.addr,
                                                graceTicks,
                                                pollTickMs);
            if (!ok)
                ++failCounts[ti];
            perTarget << QString("%1(ok=%2)")
                             .arg(target.name)
                             .arg(ok);
        }

        logInfo(QString("%1 iter=%2 %3")
                    .arg(nowTs())
                    .arg(i + 1)
                    .arg(perTarget.join(" ")));
    }

    int totalFails = 0;
    QStringList summaryParts;
    for (std::size_t ti = 0; ti < targets.size(); ++ti)
    {
        totalFails += failCounts[ti];
        summaryParts << QString("%1(fail=%2/%3)")
                            .arg(targets[ti].name)
                            .arg(failCounts[ti])
                            .arg(iterations);
    }

    logInfo(QString("%1 WaitConnect smoke summary: %2")
                .arg(nowTs())
                .arg(summaryParts.join(" ")));

    return totalFails == 0;
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    qputenv("SGITEM_TRACE", QByteArrayLiteral("1"));

    const QString portName = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("COM17");
    const std::optional<int> forcedModernAddr =
        (argc > 2) ? std::optional<int>(QString::fromLocal8Bit(argv[2]).toInt()) : std::nullopt;
    const std::optional<int> forcedLegacyAddr =
        (argc > 3) ? std::optional<int>(QString::fromLocal8Bit(argv[3]).toInt()) : std::nullopt;
    const QStringList args = QCoreApplication::arguments();
    const bool destructive = args.contains("--destructive");
    const bool broadcastSweep = args.contains("--broadcast-sweep");
    const bool graceSweep = args.contains("--grace-sweep");
    const bool waitConnectSmoke = args.contains("--waitconnect-smoke");
    const bool singleLegacyBroadcastSafeWrite = args.contains("--single-legacy-broadcast-safe-write");
    const bool singleLegacyAddressSafeWrite = args.contains("--single-legacy-address-safe-write");
    const bool modernResetExchangeCheck = args.contains("--modern-reset-exchange-check");
    const bool addressedReadCheck = args.contains("--addressed-read-check");
    const bool mixedReadCheck = args.contains("--mixed-read-check");
    std::optional<int> targetNetAddr;
    int iterationsPerDelay = 10;
    const int sweepArgIndex = args.indexOf("--sweep-iterations");
    if (sweepArgIndex >= 0 && (sweepArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(sweepArgIndex + 1).toInt(&ok);
        if (ok && parsed > 0)
            iterationsPerDelay = parsed;
    }

    int graceIterations = 8;
    const int graceIterArgIndex = args.indexOf("--grace-iterations");
    if (graceIterArgIndex >= 0 && (graceIterArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(graceIterArgIndex + 1).toInt(&ok);
        if (ok && parsed > 0)
            graceIterations = parsed;
    }

    int pollTickMs = 15;
    const int tickArgIndex = args.indexOf("--poll-tick-ms");
    if (tickArgIndex >= 0 && (tickArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(tickArgIndex + 1).toInt(&ok);
        if (ok && parsed > 0)
            pollTickMs = parsed;
    }

    int waitConnectGraceTicks = 6;
    const int graceTicksArgIndex = args.indexOf("--grace-ticks");
    if (graceTicksArgIndex >= 0 && (graceTicksArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(graceTicksArgIndex + 1).toInt(&ok);
        if (ok && parsed > 0)
            waitConnectGraceTicks = parsed;
    }

    int smokeIterations = 30;
    const int smokeIterArgIndex = args.indexOf("--iterations");
    if (smokeIterArgIndex >= 0 && (smokeIterArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(smokeIterArgIndex + 1).toInt(&ok);
        if (ok && parsed > 0)
            smokeIterations = parsed;
    }

    int postResetDelayMs = 0;
    const int resetDelayArgIndex = args.indexOf("--post-reset-delay-ms");
    if (resetDelayArgIndex >= 0 && (resetDelayArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(resetDelayArgIndex + 1).toInt(&ok);
        if (ok && parsed >= 0)
            postResetDelayMs = parsed;
    }

    const int targetNetAddrArgIndex = args.indexOf("--set-net-addr");
    if (targetNetAddrArgIndex >= 0 && (targetNetAddrArgIndex + 1) < args.size())
    {
        bool ok = false;
        const int parsed = args.at(targetNetAddrArgIndex + 1).toInt(&ok);
        if (ok && parsed >= 0 && parsed <= 247)
            targetNetAddr = parsed;
    }
    logInfo(QString("%1 Starting smoke test on %2").arg(nowTs(), portName));
    logInfo(QString("%1 Mode: %2").arg(nowTs(), destructive ? "destructive" : "read-only"));
    logInfo(QString("%1 Trace log: %2").arg(nowTs(), traceLogPath()));
    resetTraceLog();
    if (broadcastSweep)
        logInfo(QString("%1 Broadcast sweep mode enabled").arg(nowTs()));
    if (graceSweep)
        logInfo(QString("%1 Grace sweep mode enabled").arg(nowTs()));
    if (waitConnectSmoke)
        logInfo(QString("%1 WaitConnect smoke mode enabled").arg(nowTs()));
    if (singleLegacyBroadcastSafeWrite)
    {
        if (targetNetAddr.has_value())
            logInfo(QString("%1 Broadcast write target net addr=%2").arg(nowTs()).arg(*targetNetAddr));
        logInfo(QString("%1 Single legacy broadcast safe-write mode enabled").arg(nowTs()));
    }
    if (singleLegacyAddressSafeWrite)
        logInfo(QString("%1 Single legacy address safe-write mode enabled").arg(nowTs()));
    if (modernResetExchangeCheck)
        logInfo(QString("%1 Modern reset exchange check mode enabled").arg(nowTs()));
    if (addressedReadCheck)
        logInfo(QString("%1 Addressed read check mode enabled").arg(nowTs()));

    device::DeviceBackend backend;
    if (!backend.OpenPort(portName))
    {
        logErr(QString("%1 Failed to open port %2").arg(nowTs(), portName));
        return 2;
    }

    constexpr int kSessions = 4;
    for (int i = 0; i < kSessions; ++i)
    {
        if (!backend.OpenProtocol(i, false))
        {
            logErr(QString("%1 OpenProtocol failed for session %2").arg(nowTs()).arg(i));
            return 3;
        }
        backend.SetLegacyFallbackEnabled(i, true);
        backend.DisconnectDevice(i);
    }

    if (singleLegacyBroadcastSafeWrite)
    {
        const bool ok = runSingleLegacyBroadcastSafeWrite(backend, 0, targetNetAddr);
        return ok ? 0 : 13;
    }

    if (singleLegacyAddressSafeWrite)
    {
        const bool ok = runSingleLegacyAddressSafeWrite(backend, 0, forcedLegacyAddr);
        return ok ? 0 : 14;
    }

    if (modernResetExchangeCheck)
    {
        const bool ok = runModernResetExchangeCheck(backend, 0, forcedModernAddr);
        return ok ? 0 : 15;
    }

    if (addressedReadCheck)
    {
        const int targetAddr = forcedModernAddr.value_or(1);
        const bool ok = runAddressedReadCheck(backend, 0, targetAddr);
        return ok ? 0 : 16;
    }

    if (mixedReadCheck)
    {
        if (!forcedModernAddr || !forcedLegacyAddr || *forcedModernAddr < 1 || *forcedModernAddr > 247 ||
            *forcedLegacyAddr < 1 || *forcedLegacyAddr > 247 || *forcedModernAddr == *forcedLegacyAddr)
        {
            logErr(QStringLiteral("Mixed read requires distinct modern and legacy addresses in 1..247"));
            return 17;
        }
        return runMixedReadCheck(backend, *forcedModernAddr, *forcedLegacyAddr, smokeIterations) ? 0 : 17;
    }

    std::optional<int> modernAddr = forcedModernAddr;
    std::optional<int> legacyAddr = forcedLegacyAddr;

    if (!modernAddr.has_value() || !legacyAddr.has_value())
    {
        logInfo(QString("%1 Scanning addresses 0..247").arg(nowTs()));
        for (int addr = 0; addr <= 247; ++addr)
        {
            const auto r = probeAddress(backend, 2, addr, true);
            if (r.connected)
                printProbe(addr, r);

            if (r.connected && !r.deprecated && !modernAddr.has_value())
                modernAddr = addr;
            if (r.connected && r.deprecated && !legacyAddr.has_value())
                legacyAddr = addr;

            if (modernAddr.has_value() && legacyAddr.has_value())
                break;
        }
    }

    if (!modernAddr.has_value())
        modernAddr = 1;

    if (!legacyAddr.has_value())
    {
        logErr(QString("%1 Legacy device not found in 0..247").arg(nowTs()));
        return 4;
    }

    logInfo(QString("%1 Detected modern addr=%2 legacy addr=%3").arg(nowTs()).arg(*modernAddr).arg(*legacyAddr));

    const std::vector<SweepTarget> sweepTargets = {
        {QString("session0@%1").arg(*modernAddr), 0, *modernAddr},
        {QString("session1@%1").arg(*legacyAddr), 1, *legacyAddr}
    };
    const SweepTarget pollTarget = sweepTargets.front();
    const SweepTarget writeTarget = sweepTargets.back();

    if (broadcastSweep)
    {
        if (!destructive)
        {
            logErr(QString("%1 --broadcast-sweep requires --destructive").arg(nowTs()));
            return 7;
        }

        const bool ok = runBroadcastSweep(backend, sweepTargets, iterationsPerDelay);
        return ok ? 0 : 8;
    }

    if (graceSweep)
    {
        if (!destructive)
        {
            logErr(QString("%1 --grace-sweep requires --destructive").arg(nowTs()));
            return 9;
        }

        const bool ok = runGraceSweep(backend, sweepTargets, graceIterations, pollTickMs);
        return ok ? 0 : 10;
    }

    if (waitConnectSmoke)
    {
        if (!destructive)
        {
            logErr(QString("%1 --waitconnect-smoke requires --destructive").arg(nowTs()));
            return 11;
        }

        const bool ok = runWaitConnectSmoke(backend,
                                            sweepTargets,
                                            smokeIterations,
                                            waitConnectGraceTicks,
                                            pollTickMs,
                                            postResetDelayMs);
        return ok ? 0 : 12;
    }

    backend.ConnectDevice(pollTarget.sessionIndex, static_cast<uint8_t>(pollTarget.addr));
    backend.ConnectDevice(writeTarget.sessionIndex, static_cast<uint8_t>(writeTarget.addr));
    waitNotBusy(backend, pollTarget.sessionIndex, 2200);
    waitNotBusy(backend, writeTarget.sessionIndex, 2200);

    logInfo(QString("%1 Warmup mixed polling...").arg(nowTs()));
    for (int i = 0; i < 25; ++i)
    {
        backend.GetData(pollTarget.sessionIndex);
        backend.GetData(writeTarget.sessionIndex);
        waitNotBusy(backend, pollTarget.sessionIndex, 1800);
        waitNotBusy(backend, writeTarget.sessionIndex, 1800);
        pumpEvents(10);
    }

    int concurrentPollTicks = 0;
    QTimer concurrentPeerPoll;
    concurrentPeerPoll.setInterval(15);
    QObject::connect(&concurrentPeerPoll, &QTimer::timeout, [&]() {
        const auto peerState = backend.GetState(pollTarget.sessionIndex);
        if (!peerState.Busy)
            backend.GetData(pollTarget.sessionIndex);
        ++concurrentPollTicks;
    });

    backend.GetData(writeTarget.sessionIndex);
    waitNotBusy(backend, writeTarget.sessionIndex, 2200);
    auto legacyBeforeData = backend.Result(writeTarget.sessionIndex);
    const auto legacyBeforeState = backend.GetState(writeTarget.sessionIndex);
    logInfo(QString("%1 %2 before write: connected=%3 noError=%4")
                .arg(nowTs())
                .arg(writeTarget.name)
                .arg(legacyBeforeState.Connected)
                .arg(legacyBeforeState.NoError));
    if (legacyBeforeData != nullptr)
    {
        logInfo(QString("%1 Legacy data: net=%2 sn=%3 valve=%4 A1=%5 B1=%6")
                    .arg(nowTs())
                    .arg(legacyBeforeData->Nnum)
                    .arg(legacyBeforeData->Snum)
                    .arg(legacyBeforeData->Valv)
                    .arg(static_cast<double>(legacyBeforeData->A1.toFloat()), 0, 'f', 4)
                    .arg(static_cast<double>(legacyBeforeData->B1.toFloat()), 0, 'f', 4));
    }

    if (legacyBeforeData != nullptr && destructive)
    {
        domain::PrimarySettings ps{};
        ps.Nnum = static_cast<uint8_t>(writeTarget.addr);
        ps.Valv = legacyBeforeData->Valv ? 0 : 1;
        ps.flags.Valve = 1;

        logInfo(QString("%1 Issuing SetPrimarySettings(Valve=%2) to %3...")
                    .arg(nowTs())
                    .arg(ps.Valv)
                    .arg(writeTarget.name));
        if (!concurrentPeerPoll.isActive())
        {
            concurrentPeerPoll.start();
            logInfo(QString("%1 Started concurrent polling on %2 while writing %3...")
                        .arg(nowTs())
                        .arg(pollTarget.name)
                        .arg(writeTarget.name));
        }
        backend.SetPrimarySettings(writeTarget.sessionIndex, ps);
        const bool settingsDone = waitNotBusy(backend, writeTarget.sessionIndex, 5000);
        const auto settingsState = backend.GetState(writeTarget.sessionIndex);
        logInfo(QString("%1 SetPrimarySettings done=%2 connected=%3 noError=%4 writeResult=%5")
                    .arg(nowTs())
                    .arg(settingsDone)
                    .arg(settingsState.Connected)
                    .arg(settingsState.NoError)
                    .arg(static_cast<int>(settingsState.lastWriteResult)));

        backend.GetData(writeTarget.sessionIndex);
        waitNotBusy(backend, writeTarget.sessionIndex, 2200);
        auto afterSettingsData = backend.Result(writeTarget.sessionIndex);
        if (afterSettingsData != nullptr)
        {
            logInfo(QString("%1 Legacy after settings: net=%2 sn=%3 valve=%4 A1=%5 B1=%6")
                        .arg(nowTs())
                        .arg(afterSettingsData->Nnum)
                        .arg(afterSettingsData->Snum)
                        .arg(afterSettingsData->Valv)
                        .arg(static_cast<double>(afterSettingsData->A1.toFloat()), 0, 'f', 4)
                        .arg(static_cast<double>(afterSettingsData->B1.toFloat()), 0, 'f', 4));
        }
    }

    if (destructive)
    {
        logInfo(QString("%1 Issuing ResetCalibration to %2...").arg(nowTs(), writeTarget.name));
        if (!concurrentPeerPoll.isActive())
        {
            concurrentPeerPoll.start();
            logInfo(QString("%1 Started concurrent polling on %2 while writing %3...")
                        .arg(nowTs())
                        .arg(pollTarget.name)
                        .arg(writeTarget.name));
        }
        backend.ResetCalibration(writeTarget.sessionIndex);
        const bool writeDone = waitNotBusy(backend, writeTarget.sessionIndex, 5000);
        const auto writeState = backend.GetState(writeTarget.sessionIndex);
        logInfo(QString("%1 ResetCalibration done=%2 connected=%3 noError=%4 writeResult=%5")
                    .arg(nowTs())
                    .arg(writeDone)
                    .arg(writeState.Connected)
                    .arg(writeState.NoError)
                    .arg(static_cast<int>(writeState.lastWriteResult)));

        concurrentPeerPoll.stop();
        logInfo(QString("%1 Concurrent %2 poll ticks during writes=%3")
                    .arg(nowTs())
                    .arg(pollTarget.name)
                    .arg(concurrentPollTicks));
    }

    pumpEvents(250);
    backend.GetData(writeTarget.sessionIndex);
    waitNotBusy(backend, writeTarget.sessionIndex, 2200);
    auto afterSameData = backend.Result(writeTarget.sessionIndex);
    const auto afterSameState = backend.GetState(writeTarget.sessionIndex);
    logInfo(QString("%1 %2 after reset (same addr): connected=%3 noError=%4")
                .arg(nowTs())
                .arg(writeTarget.name)
                .arg(afterSameState.Connected)
                .arg(afterSameState.NoError));
    if (afterSameData != nullptr)
    {
        logInfo(QString("%1 Legacy data after reset: net=%2 sn=%3 valve=%4 A1=%5 B1=%6")
                    .arg(nowTs())
                    .arg(afterSameData->Nnum)
                    .arg(afterSameData->Snum)
                    .arg(afterSameData->Valv)
                    .arg(static_cast<double>(afterSameData->A1.toFloat()), 0, 'f', 4)
                    .arg(static_cast<double>(afterSameData->B1.toFloat()), 0, 'f', 4));
    }

    std::optional<int> movedAddr;
    if (!afterSameState.Connected)
    {
        for (int addr = 1; addr <= 247; ++addr)
        {
            if (addr == writeTarget.addr)
                continue;
            const auto r = probeAddress(backend, 3, addr, true);
            if (r.connected && r.deprecated)
            {
                movedAddr = addr;
                logInfo(QString("%1 Legacy moved candidate:").arg(nowTs()));
                printProbe(addr, r);
                break;
            }
        }
    }

    if (movedAddr.has_value())
    {
        logErr(QString("%1 FAIL: %2 address changed from %3 to %4")
                   .arg(nowTs())
                   .arg(writeTarget.name)
                   .arg(writeTarget.addr)
                   .arg(*movedAddr));
        return 5;
    }

    if (!afterSameState.Connected)
    {
        logErr(QString("%1 FAIL: %2 not reachable at original address after write")
                   .arg(nowTs())
                   .arg(writeTarget.name));
        return 6;
    }

    logInfo(QString("%1 Smoke test finished").arg(nowTs()));
    return 0;
}

