#include "protocol/legacyprotocol.h"

namespace protocol
{
namespace
{
constexpr uint8_t kMagicNumber = 0xFF;
constexpr uint8_t kReadMode = 0xAA;
constexpr uint8_t kWriteMode = 0x55;
constexpr uint8_t kLegacyPayloadSize = 91;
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
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(kMagicNumber));
    request.append(static_cast<char>(kReadMode));
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(0x00));
    request.append(static_cast<char>(kLegacyPayloadSize));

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
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(0xFF));
    request.append(static_cast<char>(0xCC));
    request.append(static_cast<char>(0x00));
    request.append(static_cast<char>(temp));
    request.append(static_cast<char>(0xCC));
    request.append(static_cast<char>(0xFF));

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
    responseBuffer.clear();
    resultBuffer.clear();

    request.clear();
    request.append(static_cast<char>(kMagicNumber));
    request.append(static_cast<char>(kWriteMode));
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(20));
    request.append(static_cast<char>(40));
    request.append(QByteArray(40, '\0'));

    SendRequest();
}

void LegacyProtocol::SendRequest()
{
    if (!IsOpen())
        return;

    currentRetry++;
    timerCounter = 0;
    errCode = LegacyNoError;
    responseBuffer.clear();
    resultBuffer.clear();
    port->Send(request);
    timer.start();
}

bool LegacyProtocol::TryParseFrame()
{
    while (!responseBuffer.isEmpty() &&
           static_cast<uint8_t>(responseBuffer.at(0)) != kMagicNumber)
    {
        responseBuffer.remove(0, 1);
    }

    if (responseBuffer.size() < 4)
        return false;

    const uint8_t mode = static_cast<uint8_t>(responseBuffer.at(1));
    const uint8_t addr = static_cast<uint8_t>(responseBuffer.at(2));
    const uint8_t len = static_cast<uint8_t>(responseBuffer.at(3));
    const int frameSize = 4 + len;

    if (mode != kReadMode || len == 0)
    {
        errCode = LegacyFormatError;
        return false;
    }

    if (addr != requestedAddr)
    {
        errCode = LegacyFormatError;
        return false;
    }

    if (responseBuffer.size() < frameSize)
        return false;

    resultBuffer = responseBuffer.mid(4, len);
    responseBuffer.remove(0, frameSize);
    errCode = LegacyNoError;
    return true;
}

bool LegacyProtocol::TryParseWriteAck()
{
    if (responseBuffer.size() < 2)
        return false;

    for (int i = 0; i + 1 < responseBuffer.size(); ++i)
    {
        if (static_cast<uint8_t>(responseBuffer.at(i)) == 0xFE &&
            static_cast<uint8_t>(responseBuffer.at(i + 1)) == 0xFE)
        {
            errCode = LegacyNoError;
            return true;
        }
    }

    return false;
}

void LegacyProtocol::ReadyRead()
{
    if (!timer.isActive() || !IsOpen())
        return;

    responseBuffer.append(port->ReadAll());

    if ((!writeMode && TryParseFrame()) || (writeMode && TryParseWriteAck()))
    {
        timer.stop();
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
        emit WriteFinished(false);
    else
        emit ReadFinished();
}
} // namespace protocol
