#include <QCoreApplication>
#include <QDateTime>
#include <QThread>
#include <QString>
#include <QTimer>
#include <optional>
#include <cstdio>

#include "device/devicebackend.h"

namespace
{
QString nowTs()
{
    return QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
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
    std::optional<domain::SgitemData> data;
};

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
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    const QString portName = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("COM17");
    const std::optional<int> forcedModernAddr =
        (argc > 2) ? std::optional<int>(QString::fromLocal8Bit(argv[2]).toInt()) : std::nullopt;
    const std::optional<int> forcedLegacyAddr =
        (argc > 3) ? std::optional<int>(QString::fromLocal8Bit(argv[3]).toInt()) : std::nullopt;
    const QStringList args = QCoreApplication::arguments();
    const bool destructive = args.contains("--destructive");
    logInfo(QString("%1 Starting smoke test on %2").arg(nowTs(), portName));
    logInfo(QString("%1 Mode: %2").arg(nowTs(), destructive ? "destructive" : "read-only"));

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

    backend.ConnectDevice(0, static_cast<uint8_t>(*modernAddr));
    backend.ConnectDevice(1, static_cast<uint8_t>(*legacyAddr));
    waitNotBusy(backend, 0, 2200);
    waitNotBusy(backend, 1, 2200);

    logInfo(QString("%1 Warmup mixed polling...").arg(nowTs()));
    for (int i = 0; i < 25; ++i)
    {
        backend.GetData(0);
        backend.GetData(1);
        waitNotBusy(backend, 0, 1800);
        waitNotBusy(backend, 1, 1800);
        pumpEvents(10);
    }

    int concurrentModernPollTicks = 0;
    QTimer concurrentModernPoll;
    concurrentModernPoll.setInterval(15);
    QObject::connect(&concurrentModernPoll, &QTimer::timeout, [&]() {
        const auto s0 = backend.GetState(0);
        if (!s0.Busy)
            backend.GetData(0);
        ++concurrentModernPollTicks;
    });

    backend.GetData(1);
    waitNotBusy(backend, 1, 2200);
    auto legacyBeforeData = backend.Result(1);
    const auto legacyBeforeState = backend.GetState(1);
    logInfo(QString("%1 Legacy before write: connected=%2 noError=%3")
                .arg(nowTs())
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
        ps.Nnum = static_cast<uint8_t>(*legacyAddr);
        ps.Valv = legacyBeforeData->Valv ? 0 : 1;
        ps.flags.Valve = 1;

        logInfo(QString("%1 Issuing SetPrimarySettings(Valve=%2) to legacy...")
                    .arg(nowTs())
                    .arg(ps.Valv));
        if (!concurrentModernPoll.isActive())
        {
            concurrentModernPoll.start();
            logInfo(QString("%1 Started concurrent modern polling while writing legacy...")
                        .arg(nowTs()));
        }
        backend.SetPrimarySettings(1, ps);
        const bool settingsDone = waitNotBusy(backend, 1, 5000);
        const auto settingsState = backend.GetState(1);
        logInfo(QString("%1 SetPrimarySettings done=%2 connected=%3 noError=%4 writeResult=%5")
                    .arg(nowTs())
                    .arg(settingsDone)
                    .arg(settingsState.Connected)
                    .arg(settingsState.NoError)
                    .arg(static_cast<int>(settingsState.lastWriteResult)));

        backend.GetData(1);
        waitNotBusy(backend, 1, 2200);
        auto afterSettingsData = backend.Result(1);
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
        logInfo(QString("%1 Issuing ResetCalibration to legacy session...").arg(nowTs()));
        if (!concurrentModernPoll.isActive())
        {
            concurrentModernPoll.start();
            logInfo(QString("%1 Started concurrent modern polling while writing legacy...")
                        .arg(nowTs()));
        }
        backend.ResetCalibration(1);
        const bool writeDone = waitNotBusy(backend, 1, 5000);
        const auto writeState = backend.GetState(1);
        logInfo(QString("%1 ResetCalibration done=%2 connected=%3 noError=%4 writeResult=%5")
                    .arg(nowTs())
                    .arg(writeDone)
                    .arg(writeState.Connected)
                    .arg(writeState.NoError)
                    .arg(static_cast<int>(writeState.lastWriteResult)));

        concurrentModernPoll.stop();
        logInfo(QString("%1 Concurrent modern poll ticks during writes=%2")
                    .arg(nowTs())
                    .arg(concurrentModernPollTicks));
    }

    pumpEvents(250);
    backend.GetData(1);
    waitNotBusy(backend, 1, 2200);
    auto afterSameData = backend.Result(1);
    const auto afterSameState = backend.GetState(1);
    logInfo(QString("%1 Legacy after reset (same addr): connected=%2 noError=%3")
                .arg(nowTs())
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
            if (addr == *legacyAddr)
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
        logErr(QString("%1 FAIL: legacy address changed from %2 to %3").arg(nowTs()).arg(*legacyAddr).arg(*movedAddr));
        return 5;
    }

    if (!afterSameState.Connected)
    {
        logErr(QString("%1 FAIL: legacy not reachable at original address after write").arg(nowTs()));
        return 6;
    }

    logInfo(QString("%1 Smoke test finished").arg(nowTs()));
    return 0;
}
