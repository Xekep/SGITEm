#include "protocol/modern/modbusprotocol.h"
#include "utils/tracelogger.h"

namespace protocol
{
namespace
{
constexpr uint16_t kDhHandshakeWriteStartRegister = 1496;
constexpr uint16_t kDhHandshakeReadPublicKeyRegister = 1499;

inline bool hasFlag(RequestFlags flags, RequestFlag flag)
{
    return (flags & static_cast<RequestFlags>(flag)) != 0;
}

bool matchesExpectedWriteSlave(uint8_t actual,
                               uint8_t expected,
                               const std::optional<uint8_t>& alternate)
{
    return actual == expected || (alternate.has_value() && actual == *alternate);
}

QString toHex(const QByteArray& data)
{
    return utils::TraceLogger::ToHex(data);
}

QString toHexPreview(const QByteArray& data, int maxBytes = 64)
{
    return utils::TraceLogger::ToHexPreview(data, maxBytes);
}

void traceLog(const QString& line)
{
    utils::TraceLogger::Write("modbus", line);
}
}

ModbusProtocol::~ModbusProtocol()
{
    CloseProtocol();
}

bool ModbusProtocol::OpenProtocol(device::Port* port)
{
    if (port == nullptr || !port->IsOpen())
        return false;

    this->port = port;
    readyReadConnection = connect(port, SIGNAL(readyRead()), this, SLOT(ReadyRead()));
    timerConnection = connect(&timer, &QTimer::timeout, this, &ModbusProtocol::Timeout);
    state = NotConnected;
    errCode = NoError;
    emit StateChanged(true);
    return true;
}

bool ModbusProtocol::IsOpen()
{
    return port != nullptr && port->IsOpen();
}

void ModbusProtocol::CloseProtocol()
{
    timer.stop();
    if (readyReadConnection)
        QObject::disconnect(readyReadConnection);
    if (timerConnection)
        QObject::disconnect(timerConnection);
    port = nullptr;
    readyReadConnection = QMetaObject::Connection{};
    timerConnection = QMetaObject::Connection{};

    state = NotConnected;
    alternateWriteResponseSlaveAddr.reset();
    emit StateChanged(false);
}

void ModbusProtocol::Abort()
{
    timer.stop();
    responseBuffer.clear();
    resultBuffer.clear();
    request.clear();
    timerCounter = 0;
    currentRetry = 0;
    currentTimeout = 0;
    errCode = NoError;
    state = NotConnected;
    alternateWriteResponseSlaveAddr.reset();
}

void ModbusProtocol::SetReadTimeout(uint newTimeout)
{
    readTimeoutMs = newTimeout;
}

void ModbusProtocol::SetWriteTimeout(uint newTimeout)
{
    writeTimeoutMs = newTimeout;
}

void ModbusProtocol::Timeout()
{
    if (TryFinalizeSuccessfulResponse())
        return;

    auto retryOrFail = [this]() {
        if (timerCounter < currentTimeout)
        {
            timerCounter += timerTimeout;
            return;
        }

        if (currentRetry <= numberOfRetries)
        {
            SendRequest();
            return;
        }

        timer.stop();
        traceLog(QString("timeout fail state=%1 slave=%2 err=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(errCode)
                     .arg(toHexPreview(responseBuffer)));
        const uint failedState = state;
        const bool handshakeFailure = failedState == HandShake1 || failedState == HandShake2;
        if (handshakeFailure)
        {
            state = NotConnected;
            emit Connected(false);
            return;
        }

        const auto function = static_cast<uint8_t>(request.at(1));
        if (function == kWriteSingleHoldingRegister || function == kWriteMultipleHoldingRegisters)
        {
            alternateWriteResponseSlaveAddr.reset();
            emit WriteFinished();
            return;
        }

        // A transient read miss on an already established encrypted session
        // must not drop the session and force a new handshake/key exchange.
        if (failedState == NowConnected)
        {
            emit ReadFinished();
            return;
        }

        state = NotConnected;
        emit Connected(false);

        if (errCode == ReadError)
            emit ReadFinished();
    };

    QByteArray buff = responseBuffer;
    if (buff.length() < kModbusMinFrameSize)
    {
        errCode = TimeoutError;
        traceLog(QString("timeout short frame state=%1 slave=%2 rx=%3")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(toHexPreview(buff)));
        retryOrFail();
        return;
    }

    if (state == NowConnected)
    {
        buff.remove(0, 1);
        buff = encrypt.decrypt(buff);
        ArrayTrimEnd(buff);
        if (buff.length() < kModbusMinFrameSize)
        {
            errCode = TimeoutError;
            traceLog(QString("timeout short decrypted frame state=%1 slave=%2 rx=%3")
                         .arg(state)
                         .arg(slaveAddr)
                         .arg(toHexPreview(buff)));
            retryOrFail();
            return;
        }
    }

    const uint func = static_cast<uint8_t>(buff.at(1));
    if ((func & ~static_cast<uint>(kException)) != static_cast<uint8_t>(request.at(1)))
    {
        errCode = TimeoutError;
        retryOrFail();
        return;
    }
    const uint8_t slave = static_cast<uint8_t>(buff.at(0));
    const bool writeResponse = (func == kWriteMultipleHoldingRegisters || func == kWriteSingleHoldingRegister);
    if ((writeResponse && !matchesExpectedWriteSlave(slave, slaveAddr, alternateWriteResponseSlaveAddr)) ||
        (!writeResponse && slave != slaveAddr))
    {
        errCode = TimeoutError;
        traceLog(QString("timeout slave mismatch expected=%1 actual=%2 alt=%3 rx=%4")
                     .arg(slaveAddr)
                     .arg(slave)
                     .arg(alternateWriteResponseSlaveAddr.has_value() ? QString::number(*alternateWriteResponseSlaveAddr) : QStringLiteral("-"))
                     .arg(toHexPreview(buff)));
        responseBuffer.clear();
        retryOrFail();
        return;
    }

    const bool checkCRC = Crc16::Calculate(buff) == 0;
    if (!checkCRC)
    {
        errCode = CRCError;
        traceLog(QString("crc error state=%1 slave=%2 rx=%3")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(toHexPreview(buff)));
        retryOrFail();
        return;
    }

    if (func & kException)
    {
        if (func & kReadHoldingRegisters)
            errCode = ReadError;
        else if (func & kWriteMultipleHoldingRegisters)
            errCode = WriteError;
        else if (func & kWriteSingleHoldingRegister)
            errCode = WriteError;

        traceLog(QString("exception response state=%1 slave=%2 func=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(func)
                     .arg(toHexPreview(buff)));
        retryOrFail();
        return;
    }

    if (func == kWriteMultipleHoldingRegisters || func == kWriteSingleHoldingRegister)
    {
        errCode = NoError;
        traceLog(QString("write ok state=%1 slave=%2 func=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(func)
                     .arg(toHexPreview(buff)));
        if (state == HandShake1)
        {
            state = HandShake2;
            alternateWriteResponseSlaveAddr.reset();
            Handshake2();
            return;
        }
        timer.stop();
        alternateWriteResponseSlaveAddr.reset();
        emit WriteFinished();
        return;
    }

    if (func == kReadHoldingRegisters)
    {
        errCode = NoError;
        resultBuffer = buff.remove(buff.size() - 2, 2).remove(0, 3);
        traceLog(QString("read ok state=%1 slave=%2 bytes=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(resultBuffer.size())
                     .arg(toHexPreview(resultBuffer)));
        if (state == HandShake2)
        {
            state = NowConnected;
            alternateWriteResponseSlaveAddr.reset();
            GenSharedKey();
            emit Connected(true);
        }
        else
        {
            emit ReadFinished();
        }
        timer.stop();
        return;
    }

    // Unknown function code: keep previous behavior by falling back to retry path.
    errCode = TimeoutError;
    traceLog(QString("unknown function state=%1 slave=%2 func=%3 rx=%4")
                 .arg(state)
                 .arg(slaveAddr)
                 .arg(func)
                 .arg(toHexPreview(buff)));
    retryOrFail();
}

void ModbusProtocol::Handshake(uint8_t slaveAddr)
{
    this->slaveAddr = slaveAddr;
    state = HandShake1;
    Handshake1();
}

void ModbusProtocol::Handshake1()
{
    currentRetry = 1;
    const DH_PUBLIC_KEY key = encrypt.genPublicKey();
    std::vector<uint16_t> temp;
    temp.push_back(qToBigEndian(key.SmallPrime));
    temp.push_back(qToBigEndian(key.LargePrime));
    temp.push_back(qToBigEndian(key.PubKey));
    WriteMultiple(kDhHandshakeWriteStartRegister, temp);
}

void ModbusProtocol::Handshake2()
{
    Read(kDhHandshakeReadPublicKeyRegister, 1);
}

void ModbusProtocol::GenSharedKey()
{
    if (resultBuffer.size() < 2)
    {
        state = NotConnected;
        emit Connected(false);
        return;
    }
    const uint32_t key = (static_cast<uint8_t>(resultBuffer.at(0)) << 8) |
                         static_cast<uint8_t>(resultBuffer.at(1));
    encrypt.genSharedKey(key);
}

void ModbusProtocol::SetNumberOfRetries(uint number)
{
    numberOfRetries = number;
}

bool ModbusProtocol::SendRequest(RequestFlags flags)
{
    responseBuffer.clear();
    timerCounter = 0;
    errCode = NoError;
    resultBuffer.clear();
    ++currentRetry;

    QByteArray buff;
    if (state == NowConnected && !hasFlag(flags, RequestFlag::NoEncryption))
    {
        buff = encrypt.encrypt(request);
        buff.push_front(static_cast<char>(0xff));
    }
    else
    {
        buff = request;
    }

    const bool sent = IsOpen() && port->Send(buff);
    traceLog(QString("tx state=%1 slave=%2 retry=%3 timeout=%4 flags=%5 raw=%6")
                 .arg(state)
                 .arg(slaveAddr)
                 .arg(currentRetry)
                 .arg(currentTimeout)
                 .arg(flags)
                 .arg(toHex(buff)));

    if (!hasFlag(flags, RequestFlag::NoWaitResponse))
        timer.start();
    return sent;
}

void ModbusProtocol::Read(uint16_t startAddress, uint16_t valueCount)
{
    resultBuffer.clear();
    currentRetry = 1;
    request.clear();
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(kReadHoldingRegisters));
    request.append(static_cast<char>(startAddress >> 8));
    request.append(static_cast<char>(startAddress & 0xFF));
    request.append(static_cast<char>(valueCount >> 8));
    request.append(static_cast<char>(valueCount & 0xFF));
    const uint16_t crc = Crc16::Calculate(request);
    request.append(static_cast<char>(crc >> 8));
    request.append(static_cast<char>(crc & 0xFF));
    currentTimeout = readTimeoutMs;
    timer.setInterval(timerTimeout);
    SendRequest();
}

bool ModbusProtocol::WriteSingle(uint16_t address, uint16_t value, RequestFlags flags)
{
    currentRetry = 1;
    request.clear();
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(kWriteSingleHoldingRegister));
    request.append(static_cast<char>(address >> 8));
    request.append(static_cast<char>(address & 0xFF));
    request.append(static_cast<char>(value >> 8));
    request.append(static_cast<char>(value & 0xFF));
    const uint16_t crc = Crc16::Calculate(request);
    request.append(static_cast<char>(crc >> 8));
    request.append(static_cast<char>(crc & 0xFF));
    currentTimeout = writeTimeoutMs;
    timer.setInterval(timerTimeout);
    return SendRequest(flags);
}

void ModbusProtocol::WriteMultiple(uint16_t startAddress, const std::vector<uint16_t>& valueArr, RequestFlags flags)
{
    currentRetry = 1;
    request.clear();
    request.append(static_cast<char>(slaveAddr));
    request.append(static_cast<char>(kWriteMultipleHoldingRegisters));
    request.append(static_cast<char>(startAddress >> 8));
    request.append(static_cast<char>(startAddress & 0xFF));
    const uint16_t len = static_cast<uint16_t>(valueArr.size());
    request.append(static_cast<char>(len >> 8));
    request.append(static_cast<char>(len & 0xFF));
    request.append(static_cast<char>(len * 2));
    QDataStream stream(&request, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    for (const auto item : valueArr)
        stream << item;
    const uint16_t crc = Crc16::Calculate(request);
    request.append(static_cast<char>(crc >> 8));
    request.append(static_cast<char>(crc & 0xFF));
    currentTimeout = writeTimeoutMs;
    timer.setInterval(timerTimeout);
    SendRequest(flags);
}

void ModbusProtocol::ReadyRead()
{
    if (timer.isActive())
    {
        const QByteArray chunk = port->ReadAll();
        responseBuffer.append(chunk);
        if (!chunk.isEmpty())
        {
            traceLog(QString("rx state=%1 slave=%2 bytes=%3 chunk=%4")
                         .arg(state)
                         .arg(slaveAddr)
                         .arg(chunk.size())
                         .arg(toHexPreview(chunk)));
        }
        if (state == NowConnected && !responseBuffer.isEmpty() &&
            responseBuffer.at(0) != static_cast<char>(0xFF))
        {
            traceLog(QString("rx invalid encrypted frame state=%1 slave=%2 buffer=%3")
                         .arg(state)
                         .arg(slaveAddr)
                         .arg(toHexPreview(responseBuffer)));
            timer.stop();
            state = NotConnected;
            emit Connected(false);
        }

        TryFinalizeSuccessfulResponse();
    }
}

bool ModbusProtocol::TryPrepareCurrentFrame(QByteArray& buff)
{
    buff = responseBuffer;
    if (buff.length() < kModbusMinFrameSize)
        return false;

    if (state == NowConnected)
    {
        buff.remove(0, 1);
        buff = encrypt.decrypt(buff);
        ArrayTrimEnd(buff);
        if (buff.length() < kModbusMinFrameSize)
            return false;
    }

    const uint func = static_cast<uint8_t>(buff.at(1));
    int expectedLength = 0;
    if (func == kReadHoldingRegisters)
    {
        if (buff.length() < 3)
            return false;
        expectedLength = (static_cast<uint8_t>(buff.at(2)) & 0xFF) + 5;
    }
    else if (func == kWriteMultipleHoldingRegisters || func == kWriteSingleHoldingRegister)
    {
        expectedLength = 8;
    }
    else if (func & kException)
    {
        expectedLength = 5;
    }
    else
    {
        return false;
    }

    if (buff.length() < expectedLength)
        return false;

    if (buff.length() > expectedLength)
        buff.truncate(expectedLength);

    return true;
}

bool ModbusProtocol::TryFinalizeSuccessfulResponse()
{
    QByteArray buff;
    if (!TryPrepareCurrentFrame(buff))
        return false;

    const uint func = static_cast<uint8_t>(buff.at(1));
    if (request.size() < 2 || func != static_cast<uint8_t>(request.at(1)))
        return false;
    const uint8_t slave = static_cast<uint8_t>(buff.at(0));
    const bool writeResponse = (func == kWriteMultipleHoldingRegisters || func == kWriteSingleHoldingRegister);
    if ((writeResponse && !matchesExpectedWriteSlave(slave, slaveAddr, alternateWriteResponseSlaveAddr)) ||
        (!writeResponse && slave != slaveAddr))
        return false;

    if (Crc16::Calculate(buff) != 0)
        return false;

    if (func == kWriteMultipleHoldingRegisters || func == kWriteSingleHoldingRegister)
    {
        errCode = NoError;
        traceLog(QString("write ok state=%1 slave=%2 func=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(func)
                     .arg(toHexPreview(buff)));
        if (state == HandShake1)
        {
            state = HandShake2;
            alternateWriteResponseSlaveAddr.reset();
            Handshake2();
            return true;
        }
        timer.stop();
        alternateWriteResponseSlaveAddr.reset();
        emit WriteFinished();
        return true;
    }

    if (func == kReadHoldingRegisters)
    {
        errCode = NoError;
        resultBuffer = buff.remove(buff.size() - 2, 2).remove(0, 3);
        traceLog(QString("read ok state=%1 slave=%2 bytes=%3 rx=%4")
                     .arg(state)
                     .arg(slaveAddr)
                     .arg(resultBuffer.size())
                     .arg(toHexPreview(resultBuffer)));
        if (state == HandShake2)
        {
            state = NowConnected;
            alternateWriteResponseSlaveAddr.reset();
            GenSharedKey();
            emit Connected(true);
        }
        else
        {
            emit ReadFinished();
        }
        timer.stop();
        return true;
    }

    return false;
}

QByteArray& ModbusProtocol::ArrayTrimEnd(QByteArray& arr)
{
    if (arr.size() < 3)
        return arr;
    const uint func = static_cast<uint8_t>(arr.at(1));
    if (func == kReadHoldingRegisters)
    {
        const int size = (arr.at(2) & 0xFF) + 5;
        if (size < arr.length())
            arr.remove(size, arr.length() - size);
    }
    return arr;
}
} // namespace protocol

