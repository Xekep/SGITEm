#include "protocol/legacyprotocol.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>
#include <QDebug>

namespace protocol
{
namespace
{
constexpr uint8_t kMagicNumber = 0xFF;
constexpr uint8_t kReadMode = 0xAA;
constexpr uint8_t kWriteMode = 0x55;
constexpr uint8_t kLegacyPayloadSize = 90;
constexpr uint8_t kLegacyReadPayloadMin = 90;
constexpr uint8_t kLegacyReadPayloadMax = 91;

bool isLikelyLegacyPayload(const QByteArray& payload, uint8_t requestedAddr, uint8_t frameAddr)
{
    if (payload.size() < static_cast<int>(kLegacyReadPayloadMin))
        return false;

    if (payload.size() <= 80)
        return false;
    const uint8_t netAddr = static_cast<uint8_t>(payload.at(80));

    // Address matching rules:
    // - broadcast request may accept any returned net address;
    // - addressed request accepts exact frame addr or fallback addr=0;
    // - for fallback addr=0 we additionally require payload net address match.
    if (requestedAddr == 0)
        return true;

    if (frameAddr == requestedAddr)
        return netAddr == requestedAddr || netAddr == 0;

    if (frameAddr == 0)
        return netAddr == requestedAddr;

    return false;
}

QString toHex(const QByteArray& data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QString toHexPreview(const QByteArray& data, int maxBytes = 64)
{
    if (data.isEmpty())
        return QString();
    if (data.size() <= maxBytes)
        return toHex(data);
    return toHex(data.left(maxBytes)) + QString(" ...(+%1b)").arg(data.size() - maxBytes);
}

void traceLog(const QString& line)
{
    static QMutex mutex;
    QMutexLocker lock(&mutex);

    QString logDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (logDir.isEmpty())
        logDir = QCoreApplication::applicationDirPath();
    if (!QDir(logDir).exists())
        QDir().mkpath(logDir);

    const QString path = logDir + "/sgitem-trace.log";
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;

    QTextStream out(&file);
    out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
        << " [legacy] " << line << '\n';
}
}

LegacyProtocol::~LegacyProtocol()
{
    CloseProtocol();
}

bool LegacyProtocol::OpenProtocol(device::Port* port)
{
    if (port == nullptr || !port->IsOpen())
        return false;

    this->port = port;
    connect(port, SIGNAL(readyRead()), this, SLOT(ReadyRead()));
    connect(&timer, &QTimer::timeout, this, &LegacyProtocol::Timeout);
    timer.setInterval(static_cast<int>(timerStep));
    errCode = LegacyNoError;
    return true;
}

void LegacyProtocol::CloseProtocol()
{
    timer.stop();
    if (port != nullptr)
        port->disconnect();
    timer.disconnect();
    port = nullptr;
    responseBuffer.clear();
    resultBuffer.clear();
    request.clear();
    currentRetry = 0;
    writeMode = false;
    writeOpName = "none";
}

void LegacyProtocol::Abort()
{
    timer.stop();
    responseBuffer.clear();
    resultBuffer.clear();
    request.clear();
    currentRetry = 0;
    timerCounter = 0;
    errCode = LegacyNoError;
    writeMode = false;
    writeOpName = "none";
}

bool LegacyProtocol::IsOpen() const
{
    return port != nullptr && port->IsOpen();
}

void LegacyProtocol::SetReadTimeout(uint newTimeout)
{
    readTimeout = newTimeout;
}

void LegacyProtocol::SetNumberOfRetries(uint number)
{
    numberOfRetries = number;
}

void LegacyProtocol::ReadAllData(uint8_t slaveAddr)
{
    if (!IsOpen())
    {
        errCode = LegacyTimeoutError;
        emit ReadFinished();
        return;
    }

    requestedAddr = slaveAddr;
    currentRetry = 0;
    timerCounter = 0;
    errCode = LegacyNoError;
    writeMode = false;
    writeOpName = "read";
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(kMagicNumber));
    request.append(static_cast<char>(kReadMode));
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(0x00));
    request.append(static_cast<char>(kLegacyPayloadSize));

    traceLog(QString("queue read addr=%1 req=%2").arg(requestedAddr).arg(toHex(request)));
    SendRequest();
}

void LegacyProtocol::WriteAllData(uint8_t slaveAddr, const QByteArray& payload)
{
    if (!IsOpen())
    {
        errCode = LegacyTimeoutError;
        emit WriteFinished(false);
        return;
    }

    requestedAddr = slaveAddr;
    currentRetry = 0;
    timerCounter = 0;
    errCode = LegacyNoError;
    writeMode = true;
    writeOpName = "write_all_data";
    writePayload = payload.left(kLegacyPayloadSize);
    if (writePayload.size() < kLegacyPayloadSize)
        writePayload.append(QByteArray(kLegacyPayloadSize - writePayload.size(), '\0'));
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(kMagicNumber));
    request.append(static_cast<char>(kWriteMode));
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(0x00));
    request.append(static_cast<char>(kLegacyPayloadSize));
    request.append(writePayload);

    traceLog(QString("queue write_all_data addr=%1 req=%2").arg(requestedAddr).arg(toHex(request)));
    SendRequest();
}

void LegacyProtocol::WriteTempCorr(uint8_t slaveAddr, int8_t temp)
{
    if (!IsOpen())
    {
        errCode = LegacyTimeoutError;
        emit WriteFinished(false);
        return;
    }

    Q_UNUSED(slaveAddr);

    currentRetry = 0;
    timerCounter = 0;
    errCode = LegacyNoError;
    writeMode = true;
    writeOpName = "write_temp_corr";
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(0xFF));
    request.append(static_cast<char>(0xCC));
    request.append(static_cast<char>(0x00));
    request.append(static_cast<char>(temp));
    request.append(static_cast<char>(0xCC));
    request.append(static_cast<char>(0xFF));

    traceLog(QString("queue write_temp_corr addr=%1 temp=%2 req=%3")
                 .arg(slaveAddr)
                 .arg(static_cast<int>(temp))
                 .arg(toHex(request)));
    SendRequest();
}

void LegacyProtocol::ResetCalibration(uint8_t slaveAddr)
{
    if (!IsOpen())
    {
        errCode = LegacyTimeoutError;
        emit WriteFinished(false);
        return;
    }

    requestedAddr = slaveAddr;
    currentRetry = 0;
    timerCounter = 0;
    errCode = LegacyNoError;
    writeMode = true;
    writeOpName = "reset_calibration";
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(kMagicNumber));
    request.append(static_cast<char>(kWriteMode));
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(20));
    request.append(static_cast<char>(40));
    request.append(QByteArray(40, '\0'));

    traceLog(QString("queue reset_calibration addr=%1 req=%2").arg(requestedAddr).arg(toHex(request)));
    SendRequest();
}

void LegacyProtocol::SendRequest()
{
    if (!IsOpen())
        return;

    // Drop stale bytes left from previous transactions on shared bus.
    // This reduces false-positive ACK detection (FE FE) on mixed traffic.
    while (!port->ReadAll().isEmpty())
    {
    }

    currentRetry++;
    timerCounter = 0;
    errCode = LegacyNoError;
    responseBuffer.clear();
    resultBuffer.clear();
    port->Send(request);
    traceLog(QString("tx op=%1 addr=%2 retry=%3 req=%4")
                 .arg(writeOpName)
                 .arg(requestedAddr)
                 .arg(currentRetry)
                 .arg(toHex(request)));

    if (writeMode)
        qInfo().noquote() << "[legacy tx]" << writeOpName << "addr" << requestedAddr << "data" << toHex(request);
    timer.start();
}

bool LegacyProtocol::TryParseFrame()
{
    enum class ParseTryResult
    {
        Accepted,
        NeedMore,
        Rejected
    };

    while (true)
    {
        int droppedNoise = 0;
        while (!responseBuffer.isEmpty() &&
               static_cast<uint8_t>(responseBuffer.at(0)) != kMagicNumber)
        {
            responseBuffer.remove(0, 1);
            ++droppedNoise;
        }
        if (droppedNoise > 0)
        {
            traceLog(QString("parse read: dropped_noise=%1 remain=%2")
                         .arg(droppedNoise)
                         .arg(toHexPreview(responseBuffer)));
        }

        if (responseBuffer.size() < 4)
            return false;

        // Keep parsing tolerant for legacy variants and converters:
        // - short header:    FF ?? addr len payload
        // - extended header: FF ?? addr rel len payload
        const uint8_t addr = static_cast<uint8_t>(responseBuffer.at(2));
        const bool addressMatches = (requestedAddr == 0) || (addr == requestedAddr) || (addr == 0);
        if (!addressMatches)
        {
            traceLog(QString("parse read reject: addr mismatch requested=%1 frameAddr=%2 frame=%3")
                         .arg(requestedAddr)
                         .arg(addr)
                         .arg(toHexPreview(responseBuffer)));
            responseBuffer.remove(0, 1);
            continue;
        }

        auto tryParseWith = [this, addr](int headerSize, uint8_t len, QString& rejectReason) -> ParseTryResult
        {
            if (len < kLegacyReadPayloadMin || len > kLegacyReadPayloadMax)
            {
                rejectReason = QString("len out of range len=%1 header=%2").arg(len).arg(headerSize);
                return ParseTryResult::Rejected;
            }
            const int frameSize = headerSize + static_cast<int>(len);
            if (responseBuffer.size() < frameSize)
            {
                rejectReason = QString("need more bytes len=%1 header=%2 have=%3 need=%4")
                                   .arg(len)
                                   .arg(headerSize)
                                   .arg(responseBuffer.size())
                                   .arg(frameSize);
                return ParseTryResult::NeedMore;
            }

            const QByteArray payload = responseBuffer.mid(headerSize, len);
            if (!isLikelyLegacyPayload(payload, requestedAddr, addr))
            {
                const int netAddr = (payload.size() > 80) ? static_cast<uint8_t>(payload.at(80)) : -1;
                rejectReason = QString("payload check failed req=%1 frameAddr=%2 payloadNet=%3 payload=%4")
                                   .arg(requestedAddr)
                                   .arg(addr)
                                   .arg(netAddr)
                                   .arg(toHexPreview(payload));
                return ParseTryResult::Rejected;
            }

            resultBuffer = payload;
            responseBuffer.remove(0, frameSize);
            errCode = LegacyNoError;
            traceLog(QString("parse read ok: header=%1 len=%2 payloadNet=%3")
                         .arg(headerSize)
                         .arg(len)
                         .arg((payload.size() > 80) ? static_cast<uint8_t>(payload.at(80)) : -1));
            return ParseTryResult::Accepted;
        };

        const uint8_t lenShort = static_cast<uint8_t>(responseBuffer.at(3));
        QString shortReject;
        const ParseTryResult shortResult = tryParseWith(4, lenShort, shortReject);
        if (shortResult == ParseTryResult::Accepted)
            return true;

        ParseTryResult extResult = ParseTryResult::Rejected;
        QString extReject;
        if (responseBuffer.size() >= 5)
        {
            const uint8_t lenExtended = static_cast<uint8_t>(responseBuffer.at(4));
            extResult = tryParseWith(5, lenExtended, extReject);
            if (extResult == ParseTryResult::Accepted)
                return true;
        }

        // Key for fragmented converters: do not shift frame start when we only
        // miss tail bytes of an otherwise valid frame. Wait for next readyRead.
        if (shortResult == ParseTryResult::NeedMore || extResult == ParseTryResult::NeedMore)
        {
            traceLog(QString("parse read reject: short=[%1], extended=[%2], frame=%3")
                         .arg(shortReject)
                         .arg(extReject)
                         .arg(toHexPreview(responseBuffer)));
            return false;
        }

        if (responseBuffer.size() >= 5)
        {
            traceLog(QString("parse read reject: short=[%1], extended=[%2], frame=%3")
                         .arg(shortReject)
                         .arg(extReject)
                         .arg(toHexPreview(responseBuffer)));
        }
        else
        {
            traceLog(QString("parse read reject: short=[%1], frame=%2")
                         .arg(shortReject)
                         .arg(toHexPreview(responseBuffer)));
        }

        responseBuffer.remove(0, 1);
    }
}

bool LegacyProtocol::TryParseWriteAck()
{
    if (responseBuffer.isEmpty())
        return false;

    // ACK must start at frame boundary for this protocol ("FE FE").
    // Matching FE FE anywhere in mixed bus traffic causes false positives.
    while (!responseBuffer.isEmpty() &&
           static_cast<uint8_t>(responseBuffer.at(0)) != 0xFE)
    {
        responseBuffer.remove(0, 1);
    }

    if (responseBuffer.size() < 2)
        return false;

    if (static_cast<uint8_t>(responseBuffer.at(0)) == 0xFE &&
        static_cast<uint8_t>(responseBuffer.at(1)) == 0xFE)
    {
        errCode = LegacyNoError;
        traceLog(QString("ack op=%1 addr=%2 rx=%3").arg(writeOpName).arg(requestedAddr).arg(toHex(responseBuffer)));
        qInfo().noquote() << "[legacy ack]" << writeOpName << "addr" << requestedAddr << "rx" << toHex(responseBuffer);
        return true;
    }

    // First FE is not followed by FE -> shift and keep parsing.
    responseBuffer.remove(0, 1);
    return false;
}

void LegacyProtocol::ReadyRead()
{
    if (!timer.isActive() || !IsOpen())
        return;

    const QByteArray chunk = port->ReadAll();
    responseBuffer.append(chunk);
    if (!chunk.isEmpty())
    {
        traceLog(QString("rx op=%1 addr=%2 bytes=%3 chunk=%4")
                     .arg(writeOpName)
                     .arg(requestedAddr)
                     .arg(chunk.size())
                     .arg(toHexPreview(chunk)));
        if (writeMode)
            qInfo().noquote() << "[legacy rx]" << writeOpName << "addr" << requestedAddr << "chunk" << toHex(chunk);
    }

    if ((!writeMode && TryParseFrame()) || (writeMode && TryParseWriteAck()))
    {
        timer.stop();
        traceLog(QString("finish op=%1 addr=%2 success=1").arg(writeOpName).arg(requestedAddr));
        if (writeMode)
            emit WriteFinished(true);
        else
            emit ReadFinished();
    }
}

void LegacyProtocol::Timeout()
{
    if (errCode == LegacyFormatError)
    {
        timer.stop();
        if (writeMode)
            emit WriteFinished(false);
        else
            emit ReadFinished();
        return;
    }

    if (timerCounter < readTimeout)
    {
        timerCounter += timerStep;
        return;
    }

    if (currentRetry <= numberOfRetries)
    {
        SendRequest();
        return;
    }

    timer.stop();
    errCode = LegacyTimeoutError;
    if (writeMode)
        qWarning().noquote() << "[legacy timeout]" << writeOpName << "addr" << requestedAddr << "rx" << toHex(responseBuffer);
    traceLog(QString("timeout op=%1 addr=%2 retries=%3 rx=%4")
                 .arg(writeOpName)
                 .arg(requestedAddr)
                 .arg(currentRetry)
                 .arg(toHexPreview(responseBuffer)));
    if (writeMode)
        emit WriteFinished(false);
    else
        emit ReadFinished();
}
} // namespace protocol
