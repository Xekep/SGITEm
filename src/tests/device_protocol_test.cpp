#include <QtEndian>
#include <QtTest>
#include <bit>
#include <utility>

#include "device/port.h"
#include "device/sensordiscovery.h"
#include "device/devicebackend.h"
#include "device/devicesnapshotcache.h"
#include "device/threadeddevicesession.h"
#include "app/features/primarysettings/primarysettingsreadflowfeature.h"
#include "app/features/primarysettings/primarysettingswriteflow.h"
#include "protocol/modern/crc16.h"
#include "protocol/modern/teacipher.h"
#include "protocol/sgitemprotocol.h"
#include "domain/sensordiscovery.h"

namespace
{
constexpr uint8_t kAddress = 7;
constexpr int kReplyTimeoutMs = 5000;
constexpr uint16_t kSerial = 0x1234;
const QByteArray kLegacyReadRequest = QByteArray::fromHex("ffaa07005a");

class MemoryPort final : public device::Port
{
    Q_OBJECT

public:
    bool IsOpen() override { return true; }
    bool Send(const QByteArray& bytes) override
    {
        if (!acceptWrites)
            return false;
        requests.append(bytes);
        if (onSend)
            onSend(bytes);
        return true;
    }
    bool FlushWrites(int) override { return flushSucceeds; }
    QByteArray ReadAll() override { return std::exchange(incoming, {}); }

    void Deliver(const QByteArray& bytes)
    {
        incoming.append(bytes);
        emit readyRead();
    }

    QList<QByteArray> requests;
    std::function<void(const QByteArray&)> onSend;
    bool acceptWrites = true;
    bool flushSucceeds = true;

signals:
    void readyRead() override;

private:
    QByteArray incoming;
};

QByteArray withCrc(QByteArray frame)
{
    const auto crc = protocol::Crc16::Calculate(frame);
    frame.append(static_cast<char>(crc >> 8));
    frame.append(static_cast<char>(crc));
    return frame;
}

QByteArray modernReadReply(const QByteArray& payload)
{
    QByteArray frame = QByteArray::fromHex("0703");
    frame.append(static_cast<char>(payload.size()));
    frame.append(payload);
    return withCrc(frame);
}

QByteArray encryptedReply(const protocol::TeaCipher& cipher, const QByteArray& frame)
{
    return QByteArray(1, '\xff') + cipher.Encrypt(frame);
}

QByteArray modernData(int concentration = 3, int sensorType = FLAG_CH4_TYPE)
{
    QByteArray payload(132, '\0');
    payload[10] = 24;
    payload[11] = 24;
    qToLittleEndian(numeric::fixed(5).toRaw(), payload.data() + 12);
    qToLittleEndian(numeric::fixed(concentration).toRaw(), payload.data() + 20);
    payload[63] = static_cast<char>((FLAG_DOMESTIC << 4) | sensorType);
    payload[64] = kAddress;
    qToLittleEndian(kSerial, payload.data() + 66);
    return payload;
}

QByteArray legacyData(int concentration = 3)
{
    QByteArray payload(90, '\0');
    qToLittleEndian(std::bit_cast<uint32_t>(5.0f), payload.data());
    qToLittleEndian(std::bit_cast<uint32_t>(static_cast<float>(concentration)), payload.data() + 4);
    payload[64] = 23;
    qToLittleEndian(kSerial, payload.data() + 78);
    payload[80] = kAddress;
    payload[81] = 24;
    payload[82] = 0x10;
    return payload;
}

QByteArray legacyReadReply(const QByteArray& payload)
{
    return QByteArray::fromHex("ffaa075a") + payload;
}

void connectModern(protocol::SgitemProtocol& session, MemoryPort& port, protocol::TeaCipher& cipher)
{
    QSignalSpy connected(&session, &protocol::SgitemProtocol::Connected);
    QVERIFY(session.OpenProtocol(&port, false));
    session.Connect(kAddress);
    QCOMPARE(port.requests.size(), 1);
    const QByteArray firstRequest = port.requests.constLast();
    QCOMPARE(firstRequest.size(), 15);
    QCOMPARE(firstRequest.left(7), QByteArray::fromHex("071005d8000306"));
    QCOMPARE(protocol::Crc16::Calculate(firstRequest), 0);

    // A simulated peer exponent of one yields the generator as its public key
    // and the client's public key as the shared key.
    cipher.SetKeyFromSharedKey(qFromBigEndian<uint16_t>(firstRequest.constData() + 11));
    port.Deliver(withCrc(firstRequest.left(6)));
    QCOMPARE(port.requests.size(), 2);
    QCOMPARE(port.requests.constLast().left(6), QByteArray::fromHex("070305db0001"));
    port.Deliver(modernReadReply(firstRequest.mid(7, 2)));
    QCOMPARE(connected.size(), 1);
    QVERIFY(connected.at(0).at(0).toBool());
}

void connectLegacy(protocol::SgitemProtocol& session, MemoryPort& port)
{
    QSignalSpy connected(&session, &protocol::SgitemProtocol::Connected);
    QVERIFY(session.OpenProtocol(&port, false));
    session.Connect(kAddress);
    QVERIFY(!port.requests.isEmpty());
    QCOMPARE(port.requests.constLast().left(2), QByteArray::fromHex("0710"));
    QTRY_COMPARE_WITH_TIMEOUT(port.requests.constLast(), kLegacyReadRequest, kReplyTimeoutMs);
    port.Deliver(legacyReadReply(legacyData()));
    QCOMPARE(connected.size(), 1);
    QVERIFY(connected.at(0).at(0).toBool());
    QCOMPARE(session.Protocol(), device::ActiveProtocol::Legacy);
}

QByteArray requestPlaintext(const MemoryPort& port, const protocol::TeaCipher& cipher)
{
    if (port.requests.isEmpty() || !port.requests.constLast().startsWith('\xff'))
        return {};
    return cipher.Decrypt(port.requests.constLast().mid(1));
}
} // namespace

class DeviceProtocolTest final : public QObject
{
    Q_OBJECT

private slots:
    void discoveryChecksTheEntireRange();
    void discoveryCancellationAndSendFailure();
    void snapshotCacheRejectsObsoleteRefresh();
    void modernPollingAndPrimarySettings();
    void primaryReadRetriesStopOnTabChange();
    void primaryWriteInterruptedByPortLoss();
    void primaryWriteRequiresNewRead_data();
    void primaryWriteRequiresNewRead();
    void modernPollingTimeout();
    void modernWriteTimeout();
    void addressedReset_data();
    void addressedReset();
    void modernCalibration_data();
    void modernCalibration();
    void modernCoRejectsThirdCalibrationPoint();
    void legacyFallbackPollingAndWrite();
    void legacyUnchangedReadbackAfterWriteTimeout();
    void legacyUpdatedReadbackAfterWriteTimeout();
    void disabledLegacyFallback();
    void unavailablePortReportsIdleAndWriteFailure();
};

void DeviceProtocolTest::discoveryChecksTheEntireRange()
{
    using namespace domain::sensor_discovery;
    MemoryPort port;
    device::SensorDiscovery discovery;
    connect(&port, &MemoryPort::readyRead, &discovery, &device::SensorDiscovery::ReadAvailable);
    port.onSend = [&](const QByteArray& request) {
        const auto address = static_cast<unsigned char>(request.at(0));
        const auto normal = withCrc(QByteArray(1, request.at(0)) + QByteArray::fromHex("03080001000200030004"));
        switch (address)
        {
        case 1:
            port.Deliver(request + normal.left(4));
            port.Deliver(normal.mid(4));
            break;
        case 2:
            port.Deliver(withCrc(QByteArray::fromHex("038302")));
            break;
        case 3:
            port.Deliver(normal.chopped(1) + QByteArray(1, normal.back() ^ 1));
            break;
        case 4:
            QThread::msleep(kResponseWindowMs + 1);
            port.Deliver(normal);
            break;
        case 64:
            port.Deliver(withCrc(QByteArray::fromHex("408302")));
            break;
        case 128:
            port.Deliver(normal);
            break;
        }
    };

    bool completed = false;
    std::optional<QVector<int>> discovered;
    discovery.Start(port, [&](auto result) {
        discovered = std::move(result);
        completed = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(completed, kReplyTimeoutMs);
    QVERIFY(discovered);
    QCOMPARE(*discovered, (QVector<int>{1, 64, 128}));
    QCOMPARE(port.requests.size(), kLastAddress);
    for (int address = kFirstAddress; address <= kLastAddress; ++address)
    {
        const auto expected = QByteArray(1, static_cast<char>(address)) + QByteArray::fromHex("0300010004");
        QCOMPARE(port.requests[address - 1], withCrc(expected));
    }
}

void DeviceProtocolTest::discoveryCancellationAndSendFailure()
{
    MemoryPort port;
    device::SensorDiscovery discovery;
    int failures = 0;
    const auto complete = [&](auto result) {
        QVERIFY(!result);
        ++failures;
    };
    discovery.Start(port, complete);
    discovery.Cancel();
    QCOMPARE(failures, 1);
    QVERIFY(!discovery.IsActive());
    QVERIFY(port.requests.isEmpty());

    port.onSend = [&](const QByteArray&) {
        discovery.Cancel();
        QVERIFY(discovery.IsActive());
    };
    discovery.Start(port, complete);
    QTRY_COMPARE(failures, 2);
    QCOMPARE(port.requests.size(), 1);
    port.requests.clear();
    port.onSend = {};

    port.acceptWrites = false;
    discovery.Start(port, complete);
    QTRY_COMPARE(failures, 3);
    QVERIFY(!discovery.IsActive());
    QVERIFY(port.requests.isEmpty());
}

void DeviceProtocolTest::snapshotCacheRejectsObsoleteRefresh()
{
    device::DeviceSnapshotCache cache;
    const auto obsolete = cache.MarkBusy(2);
    const auto firstRead = cache.Read(2);
    QVERIFY(firstRead.snapshot.state.Busy);
    QVERIFY(firstRead.refreshToken == obsolete);
    QVERIFY(!cache.Read(2).refreshToken);

    const auto current = cache.MarkBusy(2);
    QVERIFY(cache.Read(2).refreshToken == current);
    cache.ClearFailedRefresh(2, obsolete);
    QVERIFY(!cache.Read(2).refreshToken);
    device::DeviceSnapshot reply;
    reply.state.Connected = true;
    reply.state.lastWriteResult = domain::DeviceOpResult::Success;
    QVERIFY(!cache.PublishRefresh(2, obsolete, reply, true));
    const auto whileBusy = cache.Read(2).snapshot;
    QVERIFY(whileBusy.state.Busy);
    QVERIFY(!whileBusy.state.Connected);

    cache.MarkAllDisconnected(domain::DeviceOpResult::TransportError);
    QVERIFY(!cache.PublishRefresh(2, current, reply, true));
    const auto afterClose = cache.Read(2).snapshot;
    QVERIFY(!afterClose.state.Connected);
    QVERIFY(!afterClose.state.Busy);
    QCOMPARE(afterClose.state.lastWriteResult, domain::DeviceOpResult::TransportError);
}

void DeviceProtocolTest::primaryReadRetriesStopOnTabChange()
{
    using ReadFlow = app::features::primarysettings::PrimarySettingsReadFlowFeature;
    device::DeviceBackend backend;
    device::ThreadedDeviceSession session(backend, 0);
    ReadFlow flow;
    bool currentTab = true;
    bool inProgress = false;
    int acquisitions = 0;
    int releases = 0;
    int readCompletions = 0;
    int txPulses = 0;
    std::optional<ReadFlow::Failure> failure;
    flow.Bind(session, {
        .tabIsCurrent = [&]() { return currentTab; },
        .acquireBus = [&]() { ++acquisitions; return false; },
        .releaseBus = [&]() { ++releases; },
        .setReadInProgress = [&](bool active) { inProgress = active; },
        .pulseTx = [&]() { ++txPulses; },
        .onFailure = [&](int, ReadFlow::Failure reason) { failure = reason; },
        .onReadReady = [&](const device::DeviceSnapshot&) { ++readCompletions; }
    });

    flow.Start(kAddress);
    QCOMPARE(acquisitions, 1);
    QVERIFY(inProgress);
    QTRY_VERIFY_WITH_TIMEOUT(acquisitions > 1, 500);

    currentTab = false;
    const int acquisitionsBeforeTabChange = acquisitions;
    QTRY_VERIFY_WITH_TIMEOUT(!inProgress, 500);
    QCOMPARE(releases, 1);
    QTest::qWait(170);
    QCOMPARE(acquisitions, acquisitionsBeforeTabChange);
    QCOMPARE(txPulses, 0);
    QCOMPARE(readCompletions, 0);
    QVERIFY(!failure);

    currentTab = true;
    flow.Start(-1);
    QCOMPARE(failure.value_or(ReadFlow::Failure::Timeout), ReadFlow::Failure::InvalidAddress);
    QVERIFY(!inProgress);
}

void DeviceProtocolTest::modernPollingAndPrimarySettings()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    connectModern(session, port, cipher);
    QCOMPARE(session.Protocol(), device::ActiveProtocol::Modern);

    QSignalSpy read(&session, &protocol::SgitemProtocol::ReadFinished);
    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);
    auto payload = modernData();
    session.GetData();
    QCOMPARE(requestPlaintext(port, cipher).left(6), QByteArray::fromHex("070305dc0042"));
    const auto response = encryptedReply(cipher, modernReadReply(payload));
    port.Deliver(response.left(3));
    QVERIFY(read.isEmpty());
    port.Deliver(response.mid(3));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.takeFirst().at(0).toBool());
    const auto firstSnapshot = session.Snapshot();
    QVERIFY(firstSnapshot.data);
    QCOMPARE(firstSnapshot.data->Nnum, kAddress);
    QCOMPARE(firstSnapshot.data->C.toRaw(), numeric::fixed(3).toRaw());
    QCOMPARE(firstSnapshot.data->Snum, kSerial);
    QVERIFY(firstSnapshot.lastSuccessfulReadMonotonicMs > 0);

    domain::PrimarySettings settings{};
    settings.Nnum = kAddress;
    settings.Snum = 0x3456;
    settings.P1 = 8;
    settings.P2 = 10;
    settings.Pr = 12;
    settings.flags.SerialNumber = true;
    settings.flags.Thresholds = true;
    QTest::qWait(15);
    session.SetPrimarySettings(settings);
    const auto request = requestPlaintext(port, cipher);
    QCOMPARE(request.left(7), QByteArray::fromHex("071005ea003468"));
    const auto configuration = request.mid(7, 104);
    QCOMPARE(qFromLittleEndian<int32_t>(configuration.constData()), settings.P1.toRaw());
    QCOMPARE(qFromLittleEndian<uint16_t>(configuration.constData() + 38), settings.Snum);
    QVERIFY(written.isEmpty());
    port.Deliver(encryptedReply(cipher, withCrc(request.left(6))));
    QCOMPARE(written.size(), 1);
    QVERIFY(written.takeFirst().at(0).toBool());
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::Success);
    QCOMPARE(session.Snapshot().lastSuccessfulReadMonotonicMs, firstSnapshot.lastSuccessfulReadMonotonicMs);

    payload.replace(28, configuration.size(), configuration);
    qToLittleEndian(numeric::fixed(4).toRaw(), payload.data() + 20);
    session.GetData();
    port.Deliver(encryptedReply(cipher, modernReadReply(payload)));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.takeFirst().at(0).toBool());
    const auto updated = session.Snapshot();
    QVERIFY(updated.data);
    QCOMPARE(updated.data->C.toRaw(), numeric::fixed(4).toRaw());
    QCOMPARE(updated.data->Snum, settings.Snum);
    QCOMPARE(updated.data->P1.toRaw(), settings.P1.toRaw());
    QVERIFY(updated.lastSuccessfulReadMonotonicMs > firstSnapshot.lastSuccessfulReadMonotonicMs);
}

void DeviceProtocolTest::primaryWriteInterruptedByPortLoss()
{
    using Flow = app::features::primarysettings::PrimarySettingsWriteFlow;
    using Result = domain::DeviceOpResult;
    Flow flow;
    Flow::Request request{};
    request.operationId = 41;
    request.address = kAddress;
    request.settings.Nnum = kAddress;
    QVERIFY(flow.Queue(request));
    QVERIFY(!flow.Queue(request));

    device::DeviceSnapshot snapshot;
    QCOMPARE(flow.Tick(snapshot, 1000).command, Flow::Command::Connect);
    snapshot.state.Connected = true;
    QCOMPARE(flow.Tick(snapshot, 1010).command, Flow::Command::Read);
    auto payload = std::make_shared<protocol::model::SgitemData>();
    payload->Nnum = kAddress;
    snapshot.data = payload;
    snapshot.state.NoError = true;
    snapshot.lastSuccessfulReadMonotonicMs = 1015;
    QCOMPARE(flow.Tick(snapshot, 1020).command, Flow::Command::WriteSettings);
    snapshot.state.Busy = true;
    QVERIFY(!flow.Tick(snapshot, 1030).completion);

    const auto interruption = flow.Cancel(Result::TransportError);
    QVERIFY(interruption);
    QCOMPARE(interruption->operationId, 41);
    QCOMPARE(interruption->result, Result::TransportError);
    QVERIFY(!flow.Cancel(Result::TransportError));

    snapshot.state.Busy = false;
    snapshot.state.lastWriteResult = Result::Success;
    const auto afterReconnect = flow.Tick(snapshot, 1040);
    QCOMPARE(afterReconnect.command, Flow::Command::None);
    QVERIFY(!afterReconnect.completion);

    request.operationId = 42;
    QVERIFY(flow.Queue(request));
    QCOMPARE(flow.Tick(snapshot, 1050).command, Flow::Command::Connect);
    QCOMPARE(flow.Tick(snapshot, 1060).command, Flow::Command::WriteSettings);
    snapshot.state.lastWriteResult = Result::Unknown;
    QVERIFY(!flow.Tick(snapshot, 1070).completion);
    snapshot.state.lastWriteResult = Result::Success;
    const auto newWrite = flow.Tick(snapshot, 1080);
    QVERIFY(newWrite.completion);
    QCOMPARE(newWrite.completion->operationId, 42);
    QCOMPARE(newWrite.completion->result, Result::Success);
    QVERIFY(!flow.Tick(snapshot, 1090).completion);
}

void DeviceProtocolTest::primaryWriteRequiresNewRead_data()
{
    QTest::addColumn<bool>("legacy");
    QTest::addColumn<int>("reportedAddress");
    QTest::newRow("modern-addressed") << false << static_cast<int>(kAddress);
    QTest::newRow("legacy-without-address-in-payload") << true << 0;
}

void DeviceProtocolTest::primaryWriteRequiresNewRead()
{
    QFETCH(bool, legacy);
    QFETCH(int, reportedAddress);
    using Flow = app::features::primarysettings::PrimarySettingsWriteFlow;
    Flow flow;
    Flow::Request request{};
    request.operationId = 51;
    request.address = kAddress;
    QVERIFY(flow.Queue(request));

    device::DeviceSnapshot snapshot;
    auto payload = std::make_shared<protocol::model::SgitemData>();
    payload->Nnum = static_cast<uint8_t>(reportedAddress);
    snapshot.data = payload;
    snapshot.isDeprecatedProtocol = legacy;
    snapshot.state.Connected = true;
    snapshot.state.NoError = true;
    snapshot.lastSuccessfulReadMonotonicMs = 500;
    QCOMPARE(flow.Tick(snapshot, 1000).command, Flow::Command::Connect);
    QCOMPARE(flow.Tick(snapshot, 1010).command, Flow::Command::Read);
    QCOMPARE(flow.Tick(snapshot, 1020).command, Flow::Command::Read);
    snapshot.lastSuccessfulReadMonotonicMs = 1025;
    QCOMPARE(flow.Tick(snapshot, 1030).command, Flow::Command::WriteSettings);
}

void DeviceProtocolTest::modernPollingTimeout()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    connectModern(session, port, cipher);
    QVERIFY(session.IsConnected());
    QSignalSpy read(&session, &protocol::SgitemProtocol::ReadFinished);
    session.GetData();
    QVERIFY(session.GetState().Busy);
    QTRY_COMPARE_WITH_TIMEOUT(read.size(), 1, kReplyTimeoutMs);
    QVERIFY(!read.takeFirst().at(0).toBool());
    QVERIFY(!session.GetState().Busy);
    QVERIFY(!session.GetState().NoError);

    session.GetData();
    port.Deliver(encryptedReply(cipher, modernReadReply(modernData())));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.at(0).at(0).toBool());
    QVERIFY(session.GetState().NoError);
}

void DeviceProtocolTest::modernWriteTimeout()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    connectModern(session, port, cipher);
    QVERIFY(session.IsConnected());
    session.GetData();
    port.Deliver(encryptedReply(cipher, modernReadReply(modernData())));

    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);
    QSignalSpy read(&session, &protocol::SgitemProtocol::ReadFinished);
    session.SetTempCorr(28);
    const auto request = requestPlaintext(port, cipher);
    QCOMPARE(request.left(9), QByteArray::fromHex("071005f10001020400"));
    QVERIFY(session.GetState().Busy);
    QTRY_VERIFY_WITH_TIMEOUT(!session.GetState().Busy, kReplyTimeoutMs);
    const bool writeTimedOut = written.size() == 1 && !written.at(0).at(0).toBool() &&
                               session.GetState().lastWriteResult == domain::DeviceOpResult::Timeout;
    QVERIFY(writeTimedOut);
    QVERIFY(read.isEmpty());
}

void DeviceProtocolTest::addressedReset_data()
{
    QTest::addColumn<bool>("legacy");
    QTest::newRow("modern") << false;
    QTest::newRow("legacy") << true;
}

void DeviceProtocolTest::addressedReset()
{
    QFETCH(bool, legacy);
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    const auto connectSession = [&]() {
        if (legacy)
            connectLegacy(session, port);
        else
            connectModern(session, port, cipher);
    };
    connectSession();
    QVERIFY(session.IsConnected());
    QCOMPARE(session.Protocol(), legacy ? device::ActiveProtocol::Legacy : device::ActiveProtocol::Modern);

    const auto initialRequests = port.requests.size();
    session.ResetDevice(kAddress + 1);
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::TransportError);
    session.ResetDevice(0);
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::Unsupported);
    QCOMPARE(port.requests.size(), initialRequests);

    port.flushSucceeds = false;
    session.ResetDevice(kAddress);
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::TransportError);
    QVERIFY(!session.GetState().Busy);

    session.CloseProtocol();
    port.requests.clear();
    connectSession();
    port.flushSucceeds = true;
    const auto requestsBeforeSend = port.requests.size();
    session.ResetDevice(kAddress);
    QCOMPARE(port.requests.size(), requestsBeforeSend + 1);
    QCOMPARE(port.requests.constLast(), withCrc(QByteArray::fromHex("070607d00055")));
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::Sent);
    QVERIFY(!session.GetState().Busy);
    QVERIFY(!session.IsConnected());
    session.ResetDevice(kAddress);
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::TransportError);
    QCOMPARE(port.requests.size(), requestsBeforeSend + 1);

    session.CloseProtocol();
    port.requests.clear();
    connectSession();
    port.acceptWrites = false;
    const auto requestsBeforeSendFailure = port.requests.size();
    session.ResetDevice(kAddress);
    QCOMPARE(port.requests.size(), requestsBeforeSendFailure);
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::TransportError);
}

void DeviceProtocolTest::modernCalibration_data()
{
    QTest::addColumn<int>("point");
    QTest::addColumn<int>("sensorType");
    QTest::addColumn<int>("startRegister");
    QTest::addColumn<int>("registerCount");
    QTest::addColumn<int>("gasRegister");
    QTest::newRow("ch4-pgs1") << 1 << FLAG_CH4_TYPE << 1540 << 10 << 1540;
    QTest::newRow("ch4-pgs2") << 2 << FLAG_CH4_TYPE << 1546 << 14 << 1550;
    QTest::newRow("co-pgs2") << 2 << FLAG_CO_TYPE << 1546 << 10 << 1550;
    QTest::newRow("ch4-pgs3") << 3 << FLAG_CH4_TYPE << 1556 << 10 << 1560;
}

void DeviceProtocolTest::modernCalibration()
{
    QFETCH(int, point);
    QFETCH(int, sensorType);
    QFETCH(int, startRegister);
    QFETCH(int, registerCount);
    QFETCH(int, gasRegister);
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    connectModern(session, port, cipher);
    QVERIFY(session.IsConnected());
    session.GetData();
    auto payload = modernData(3, sensorType);
    port.Deliver(encryptedReply(cipher, modernReadReply(payload)));
    const auto snapshot = session.Snapshot();
    QVERIFY(snapshot.data);
    QCOMPARE(snapshot.data->Type.SensorType, sensorType);

    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);
    using CalibrationMethod = void (protocol::SgitemProtocol::*)(numeric::fixed, uint);
    const CalibrationMethod methods[]{&protocol::SgitemProtocol::SetGasMixSettings1,
                                      &protocol::SgitemProtocol::SetGasMixSettings2,
                                      &protocol::SgitemProtocol::SetGasMixSettings3};
    const numeric::fixed gasMix(12);
    (session.*methods[point - 1])(gasMix, 42);
    const auto request = requestPlaintext(port, cipher);
    QVERIFY(request.size() >= 9 + registerCount * 2);
    QCOMPARE(request.left(2), QByteArray::fromHex("0710"));
    QCOMPARE(qFromBigEndian<uint16_t>(request.constData() + 2), startRegister);
    QCOMPARE(qFromBigEndian<uint16_t>(request.constData() + 4), registerCount);
    const int gasOffset = (gasRegister - startRegister) * 2;
    const auto registers = request.mid(7, registerCount * 2);
    QCOMPARE(qFromLittleEndian<int32_t>(registers.constData() + gasOffset), gasMix.toRaw());
    QCOMPARE(qFromLittleEndian<int32_t>(registers.constData() + gasOffset + 4), snapshot.data->U.toRaw());
    port.Deliver(encryptedReply(cipher, withCrc(request.left(6))));
    QCOMPARE(written.size(), 1);
    QVERIFY(written.at(0).at(0).toBool());

    payload.replace((startRegister - 1500) * 2, registers.size(), registers);
    session.GetData();
    port.Deliver(encryptedReply(cipher, modernReadReply(payload)));
    const auto calibrated = session.Snapshot();
    QVERIFY(calibrated.data);
    const numeric::fixed concentrations[]{calibrated.data->PGS0, calibrated.data->PGS1, calibrated.data->PGS2};
    QCOMPARE(concentrations[point - 1].toRaw(), gasMix.toRaw());
}

void DeviceProtocolTest::modernCoRejectsThirdCalibrationPoint()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    protocol::TeaCipher cipher;
    connectModern(session, port, cipher);
    QVERIFY(session.IsConnected());
    session.GetData();
    port.Deliver(encryptedReply(cipher, modernReadReply(modernData(3, FLAG_CO_TYPE))));

    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);
    const auto requestCount = port.requests.size();
    session.SetGasMixSettings3(numeric::fixed(12), 42);
    QCOMPARE(port.requests.size(), requestCount);
    QCOMPARE(written.size(), 1);
    QVERIFY(!written.at(0).at(0).toBool());
}

void DeviceProtocolTest::legacyFallbackPollingAndWrite()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    connectLegacy(session, port);
    QCOMPARE(session.Protocol(), device::ActiveProtocol::Legacy);
    QSignalSpy read(&session, &protocol::SgitemProtocol::ReadFinished);
    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);

    session.GetData();
    QCOMPARE(port.requests.constLast(), kLegacyReadRequest);
    const auto response = legacyReadReply(legacyData(6));
    port.Deliver(response.left(10));
    QVERIFY(read.isEmpty());
    port.Deliver(response.mid(10));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.takeFirst().at(0).toBool());
    const auto snapshot = session.Snapshot();
    QVERIFY(snapshot.data);
    QCOMPARE(snapshot.data->C.toRaw(), numeric::fixed(6).toRaw());

    domain::PrimarySettings settings{};
    settings.Nnum = kAddress;
    settings.Snum = 0x4567;
    settings.flags.SerialNumber = true;
    session.SetPrimarySettings(settings);
    const auto request = port.requests.constLast();
    QCOMPARE(request.size(), 95);
    QCOMPARE(request.left(5), QByteArray::fromHex("ff5507005a"));
    const auto configuration = request.mid(5);
    QCOMPARE(qFromLittleEndian<uint16_t>(configuration.constData() + 78), settings.Snum);
    QCOMPARE(configuration.at(64), legacyData().at(64));
    QVERIFY(written.isEmpty());
    port.Deliver(QByteArray::fromHex("fefe"));
    QCOMPARE(written.size(), 1);
    QVERIFY(written.takeFirst().at(0).toBool());
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::Success);

    session.GetData();
    port.Deliver(legacyReadReply(configuration));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.takeFirst().at(0).toBool());
    QVERIFY(session.Snapshot().data);
    QCOMPARE(session.Snapshot().data->Snum, settings.Snum);

    const numeric::fixed gasMix(1.25);
    session.SetGasMixSettings1(gasMix, 42);
    const auto calibrationRequest = port.requests.constLast();
    QCOMPARE(calibrationRequest.size(), 95);
    QCOMPARE(calibrationRequest.left(5), QByteArray::fromHex("ff5507005a"));
    const auto calibration = calibrationRequest.mid(5);
    QCOMPARE(std::bit_cast<float>(qFromLittleEndian<uint32_t>(calibration.constData() + 20)), 1.25f);
    QCOMPARE(std::bit_cast<float>(qFromLittleEndian<uint32_t>(calibration.constData() + 24)), 5.0f);
    QCOMPARE(qFromLittleEndian<uint16_t>(calibration.constData() + 78), settings.Snum);
    port.Deliver(QByteArray::fromHex("fefe"));
    QCOMPARE(written.size(), 1);
    QVERIFY(written.at(0).at(0).toBool());

    session.GetData();
    port.Deliver(legacyReadReply(calibration));
    QCOMPARE(read.size(), 1);
    QVERIFY(read.at(0).at(0).toBool());
    QVERIFY(session.Snapshot().data);
    QCOMPARE(session.Snapshot().data->PGS0.toRaw(), gasMix.toRaw());
}

void DeviceProtocolTest::legacyUnchangedReadbackAfterWriteTimeout()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    connectLegacy(session, port);
    QCOMPARE(session.Protocol(), device::ActiveProtocol::Legacy);
    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);

    domain::PrimarySettings settings{};
    settings.Nnum = kAddress;
    settings.Snum = 0x4567;
    settings.flags.SerialNumber = true;
    session.SetPrimarySettings(settings);
    QCOMPARE(port.requests.constLast().left(5), QByteArray::fromHex("ff5507005a"));
    for (int attempt = 0; attempt < 16 && written.isEmpty(); ++attempt)
    {
        const auto requestCount = port.requests.size();
        QTRY_VERIFY_WITH_TIMEOUT(port.requests.size() > requestCount || !written.isEmpty(), kReplyTimeoutMs);
        if (written.isEmpty())
        {
            QCOMPARE(port.requests.constLast(), kLegacyReadRequest);
            port.Deliver(legacyReadReply(legacyData()));
        }
    }
    QCOMPARE(written.size(), 1);
    QVERIFY(session.Snapshot().data);
    QCOMPARE(session.Snapshot().data->Snum, kSerial);
    QVERIFY(!written.at(0).at(0).toBool());
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::ProtocolError);
}

void DeviceProtocolTest::legacyUpdatedReadbackAfterWriteTimeout()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    connectLegacy(session, port);
    QCOMPARE(session.Protocol(), device::ActiveProtocol::Legacy);
    QSignalSpy written(&session, &protocol::SgitemProtocol::WriteFinished);

    domain::PrimarySettings settings{};
    settings.Nnum = kAddress;
    settings.Snum = 0x4567;
    settings.flags.SerialNumber = true;
    session.SetPrimarySettings(settings);
    const auto write = port.requests.constLast();
    QCOMPARE(write.size(), 95);
    QTRY_COMPARE_WITH_TIMEOUT(port.requests.constLast(), kLegacyReadRequest, kReplyTimeoutMs);
    const auto requestCount = port.requests.size();
    port.Deliver(legacyReadReply(legacyData()));
    QVERIFY(written.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(port.requests.size() > requestCount, kReplyTimeoutMs);

    auto updated = write.mid(5);
    qToLittleEndian(uint16_t{1}, updated.data() + 70);
    port.Deliver(legacyReadReply(updated));
    QCOMPARE(written.size(), 1);
    QVERIFY(written.at(0).at(0).toBool());
    QCOMPARE(session.GetState().lastWriteResult, domain::DeviceOpResult::Success);
}

void DeviceProtocolTest::disabledLegacyFallback()
{
    MemoryPort port;
    protocol::SgitemProtocol session;
    QSignalSpy connected(&session, &protocol::SgitemProtocol::Connected);
    QVERIFY(session.OpenProtocol(&port, false));
    session.SetLegacyFallbackEnabled(false);
    session.Connect(kAddress);
    QTRY_COMPARE_WITH_TIMEOUT(connected.size(), 1, kReplyTimeoutMs);
    QVERIFY(!connected.at(0).at(0).toBool());
    QVERIFY(!session.GetState().Busy);
    QVERIFY(!session.IsConnected());
    QVERIFY(!port.requests.isEmpty());
    for (const auto& request : port.requests)
        QCOMPARE(request.left(2), QByteArray::fromHex("0710"));
}

void DeviceProtocolTest::unavailablePortReportsIdleAndWriteFailure()
{
    device::DeviceBackend backend;
    QVERIFY(!backend.OpenPort(QStringLiteral("SGITEm_Test_Unavailable")));
    QVERIFY(!backend.IsPortOpen());
    QVERIFY(!backend.OpenProtocol(0));
    QVERIFY(!backend.IsProtocolOpen(0));
    QVERIFY(backend.IsTransportIdle());

    backend.ResetDevice(0, kAddress);
    QTRY_VERIFY_WITH_TIMEOUT(!backend.GetState(0).Busy, kReplyTimeoutMs);
    QCOMPARE(backend.GetState(0).lastWriteResult, domain::DeviceOpResult::TransportError);
    QTRY_VERIFY_WITH_TIMEOUT(backend.IsTransportIdle(), kReplyTimeoutMs);

    backend.Shutdown();
    QVERIFY(!backend.IsPortOpen());
    QVERIFY(!backend.IsProtocolOpen(0));
    QVERIFY(backend.IsTransportIdle());
}

QTEST_GUILESS_MAIN(DeviceProtocolTest)
#include "device_protocol_test.moc"
