#include "protocol/modbusprotocol.h"

namespace protocol
{
ModbusProtocol::~ModbusProtocol()
{
    CloseProtocol();
}

bool ModbusProtocol::OpenProtocol(device::Port* port)
{
    if (port != nullptr && port->IsOpen())
    {
        this->port = port;
        connect(port, SIGNAL(readyRead()), this, SLOT(ReadyRead()));
        connect(&timer, &QTimer::timeout, this, &ModbusProtocol::Timeout);
        state = NotConnected;
        errCode = NoError;
        emit StateChanged(true);
        return true;
    }
    return false;
}

bool ModbusProtocol::IsOpen()
{
    return port != nullptr && port->IsOpen();
}

void ModbusProtocol::CloseProtocol()
{
    timer.stop();
    if (port != nullptr)
        port->disconnect();
    port = nullptr;
    timer.disconnect();

    state = NotConnected;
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
}

void ModbusProtocol::SetReadTimeout(uint newTimeout)
{
    readtimeout = newTimeout;
}

void ModbusProtocol::SetWriteTimeout(uint newTimeout)
{
    writetimeout = newTimeout;
}

void ModbusProtocol::Timeout()
{
    QByteArray buff = responseBuffer;
    if(buff.length() < ModbusMinFrameSize)
    {
        errCode = TimeoutError;
    }
    else
    {
        if(state == NowConnected)
        {
            buff.remove(0, 1);
            buff = encrypt.decrypt(buff);
            ArrayTrimEnd(buff);
            if (buff.length() < ModbusMinFrameSize)
            {
                errCode = TimeoutError;
                goto retry_or_fail;
            }
        }
        const uint8_t slave = static_cast<uint8_t>(buff.at(0));
        if (slave != slaveAddr)
        {
            // Foreign frame on shared bus: ignore for this session.
            errCode = TimeoutError;
            responseBuffer.clear();
            goto retry_or_fail;
        }
        uint func = buff.at(1);
        bool checkCRC = crc16(buff) == 0;
        if(!checkCRC)
        {
            errCode = CRCError;
        }
        else if(func & Exception)
        {
            if(func & ReadHoldingRegisters) errCode = ReadError;
            else if(func & WriteMultipleHoldingRegisters) errCode = WriteError;
            else if(func & WriteSingleHoldingRegister) errCode = WriteError;
        }
        else if(func == WriteMultipleHoldingRegisters || func ==  WriteSingleHoldingRegister)
        {
            errCode = NoError;
            if(state == HandShake1)
            {
                state = HandShake2;
                Handshake2();
                return;
            }
            timer.stop();
            emit WriteFinished();
            return;
        }
        else if(func == ReadHoldingRegisters)
        {
            errCode = NoError;
            resultBuffer = buff.remove(buff.size() - 2, 2).remove(0, 3);
            if(state == HandShake2)
            {
                state = NowConnected;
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
    }
retry_or_fail:
    if(timerCounter < currentTimeout)
    {
        timerCounter += timerTimeout;
    }
    else if (currentRetry <= numberOfRetries)
    {
        SendRequest();
    }
    else
    {
        timer.stop();
        state = NotConnected;
        emit Connected(false);
        if(errCode == ReadError)
            emit ReadFinished();
        else if (errCode == WriteError)
            emit WriteFinished();
    }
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
    DH_PUBLIC_KEY key = encrypt.genPublicKey();
    std::vector<uint16_t> temp;
    temp.push_back(qToBigEndian(key.SmallPrime));
    temp.push_back(qToBigEndian(key.LargePrime));
    temp.push_back(qToBigEndian(key.PubKey));
    WriteMultiple(1496, temp);
}

void ModbusProtocol::Handshake2()
{
    Read(1499, 1);
}

void ModbusProtocol::GenSharedKey()
{
    if (resultBuffer.size() < 2)
    {
        state = NotConnected;
        emit Connected(false);
        return;
    }
    uint32_t key = 0;
    key = ((resultBuffer.at(0) &0xff) << 8) | (resultBuffer.at(1) & 0xff);
    encrypt.genSharedKey(key);
}
void ModbusProtocol::SetNumberOfRetries(uint number)
{
    numberOfRetries = number;
}

void ModbusProtocol::SendRequest(int flags)
{
    responseBuffer.clear();
    timerCounter = 0;
    errCode = NoError;
    resultBuffer.clear();
    currentRetry++;

    QByteArray buff;
    if(state == NowConnected && !(flags & MB_FLAG_NOENCRYPTION))
    {
        buff = encrypt.encrypt(request);
        buff.push_front(0xff);
    }
    else
        buff = request;

    port->Send(buff);

    if(!(flags & MB_FLAG_NOWAITINGRESPONSE))
    {
        timer.start();
    }
}

void ModbusProtocol::Read(uint16_t startAddress, uint16_t valueCount)
{    
    resultBuffer.clear();

    currentRetry = 1;
    request.clear();
    // РђРґСЂРµСЃ РїСЂРёР±РѕСЂР°
    request.append((char) slaveAddr);
    // Р¤СѓРЅРєС†РёСЏ
    request.append((char) ReadHoldingRegisters);
    // РђРґСЂРµСЃ СЂРµРіРёСЃС‚СЂР°
    request.append((char) (startAddress >> 8));
    request.append((char) (startAddress & 0xFF));
    // РљРѕР»РёС‡РµСЃС‚РІРѕ СЂРµРіРёСЃС‚СЂРѕРІ
    request.append((char) (valueCount >> 8));
    request.append((char) (valueCount & 0xFF));
    // РљРѕРЅС‚СЂРѕР»СЊРЅР°СЏ СЃСѓРјРјР°
    uint16_t crc = crc16(request);
    request.append((char) (crc >> 8));
    request.append((char) (crc & 0xFF));
    currentTimeout = readtimeout;
    timer.setInterval(timerTimeout);

    SendRequest();
}


void ModbusProtocol::WriteSingle(uint16_t address, uint16_t value, int flags)
{
    currentRetry = 1;
    request.clear();
    // РђРґСЂРµСЃ РїСЂРёР±РѕСЂР°
    request.append((char) slaveAddr);
    // Р¤СѓРЅРєС†РёСЏ
    request.append((char) WriteSingleHoldingRegister);
    // РђРґСЂРµСЃ СЂРµРіРёСЃС‚СЂР°
    request.append((char) (address >> 8));
    request.append((char) (address & 0xFF));
    // Р—РЅР°С‡РµРЅРёРµ
    request.append((char) (value >> 8));
    request.append((char) (value & 0xFF));
    // РљРѕРЅС‚СЂРѕР»СЊРЅР°СЏ СЃСѓРјРјР°
    uint16_t crc = crc16(request);
    request.append((char) (crc >> 8));
    request.append((char) (crc & 0xFF));

    currentTimeout = writetimeout;
    timer.setInterval(timerTimeout);

    SendRequest(flags);
}

void ModbusProtocol::WriteMultiple(uint16_t startAddress, const std::vector<uint16_t>& valueArr, int flags)
{
    currentRetry = 1;
    request.clear();
    // РђРґСЂРµСЃ РїСЂРёР±РѕСЂР°
    request.append((char) slaveAddr);
    // Р¤СѓРЅРєС†РёСЏ
    request.append((char) WriteMultipleHoldingRegisters);
    // РђРґСЂРµСЃ СЂРµРіРёСЃС‚СЂР°
    request.append((char) (startAddress >> 8));
    request.append((char) (startAddress & 0xFF));
    // РљРѕР»РёС‡РµСЃС‚РІРѕ СЂРµРіРёСЃС‚СЂРѕРІ
    uint16_t len = valueArr.size();
    request.append(len >> 8);
    request.append(len & 0xFF);
    // Р§РёСЃР»Рѕ Р±Р°Р№С‚
    request.append((char) len * 2);
    // Р—РЅР°С‡РµРЅРёРµ
    QDataStream stream(&request, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
     for(auto item: valueArr)
         stream << (item); //qToBigEndian
    // РљРѕРЅС‚СЂРѕР»СЊРЅР°СЏ СЃСѓРјРјР°
    uint16_t crc = crc16(request);
    request.append((char) (crc >> 8));
    request.append((char) (crc & 0xFF));

    currentTimeout = writetimeout;
    timer.setInterval(timerTimeout);

    SendRequest(flags);
}

void ModbusProtocol::ReadyRead()
{
    if(timer.isActive())
    {
        responseBuffer.append(port->ReadAll());
        /*!!!*/ // ???????? ??????
        if(state == NowConnected && !responseBuffer.isEmpty() && responseBuffer.at(0) != (char)0xFF)
        {
            timer.stop();
            state = NotConnected;
            emit Connected(false);
        }
    }
}
uint16_t ModbusProtocol::crc16(const QByteArray& buffer)
{
    static const uint16_t wCRCTable[] = {
    0X0000, 0XC0C1, 0XC181, 0X0140, 0XC301, 0X03C0, 0X0280, 0XC241,
    0XC601, 0X06C0, 0X0780, 0XC741, 0X0500, 0XC5C1, 0XC481, 0X0440,
    0XCC01, 0X0CC0, 0X0D80, 0XCD41, 0X0F00, 0XCFC1, 0XCE81, 0X0E40,
    0X0A00, 0XCAC1, 0XCB81, 0X0B40, 0XC901, 0X09C0, 0X0880, 0XC841,
    0XD801, 0X18C0, 0X1980, 0XD941, 0X1B00, 0XDBC1, 0XDA81, 0X1A40,
    0X1E00, 0XDEC1, 0XDF81, 0X1F40, 0XDD01, 0X1DC0, 0X1C80, 0XDC41,
    0X1400, 0XD4C1, 0XD581, 0X1540, 0XD701, 0X17C0, 0X1680, 0XD641,
    0XD201, 0X12C0, 0X1380, 0XD341, 0X1100, 0XD1C1, 0XD081, 0X1040,
    0XF001, 0X30C0, 0X3180, 0XF141, 0X3300, 0XF3C1, 0XF281, 0X3240,
    0X3600, 0XF6C1, 0XF781, 0X3740, 0XF501, 0X35C0, 0X3480, 0XF441,
    0X3C00, 0XFCC1, 0XFD81, 0X3D40, 0XFF01, 0X3FC0, 0X3E80, 0XFE41,
    0XFA01, 0X3AC0, 0X3B80, 0XFB41, 0X3900, 0XF9C1, 0XF881, 0X3840,
    0X2800, 0XE8C1, 0XE981, 0X2940, 0XEB01, 0X2BC0, 0X2A80, 0XEA41,
    0XEE01, 0X2EC0, 0X2F80, 0XEF41, 0X2D00, 0XEDC1, 0XEC81, 0X2C40,
    0XE401, 0X24C0, 0X2580, 0XE541, 0X2700, 0XE7C1, 0XE681, 0X2640,
    0X2200, 0XE2C1, 0XE381, 0X2340, 0XE101, 0X21C0, 0X2080, 0XE041,
    0XA001, 0X60C0, 0X6180, 0XA141, 0X6300, 0XA3C1, 0XA281, 0X6240,
    0X6600, 0XA6C1, 0XA781, 0X6740, 0XA501, 0X65C0, 0X6480, 0XA441,
    0X6C00, 0XACC1, 0XAD81, 0X6D40, 0XAF01, 0X6FC0, 0X6E80, 0XAE41,
    0XAA01, 0X6AC0, 0X6B80, 0XAB41, 0X6900, 0XA9C1, 0XA881, 0X6840,
    0X7800, 0XB8C1, 0XB981, 0X7940, 0XBB01, 0X7BC0, 0X7A80, 0XBA41,
    0XBE01, 0X7EC0, 0X7F80, 0XBF41, 0X7D00, 0XBDC1, 0XBC81, 0X7C40,
    0XB401, 0X74C0, 0X7580, 0XB541, 0X7700, 0XB7C1, 0XB681, 0X7640,
    0X7200, 0XB2C1, 0XB381, 0X7340, 0XB101, 0X71C0, 0X7080, 0XB041,
    0X5000, 0X90C1, 0X9181, 0X5140, 0X9301, 0X53C0, 0X5280, 0X9241,
    0X9601, 0X56C0, 0X5780, 0X9741, 0X5500, 0X95C1, 0X9481, 0X5440,
    0X9C01, 0X5CC0, 0X5D80, 0X9D41, 0X5F00, 0X9FC1, 0X9E81, 0X5E40,
    0X5A00, 0X9AC1, 0X9B81, 0X5B40, 0X9901, 0X59C0, 0X5880, 0X9841,
    0X8801, 0X48C0, 0X4980, 0X8941, 0X4B00, 0X8BC1, 0X8A81, 0X4A40,
    0X4E00, 0X8EC1, 0X8F81, 0X4F40, 0X8D01, 0X4DC0, 0X4C80, 0X8C41,
    0X4400, 0X84C1, 0X8581, 0X4540, 0X8701, 0X47C0, 0X4680, 0X8641,
    0X8201, 0X42C0, 0X4380, 0X8341, 0X4100, 0X81C1, 0X8081, 0X4040 };

    uint8_t nTemp;
    uint16_t wCRCWord = 0xFFFF;

    for (int i=0; i < buffer.length();++i)
       {
          nTemp = (uint8_t)buffer.at(i) ^ wCRCWord;
          wCRCWord >>= 8;
          wCRCWord ^= wCRCTable[nTemp];
       }
    uint16_t crc = (wCRCWord & 0xFF) << 8;
    crc |= (wCRCWord >> 8);
    return crc;
}

QByteArray& ModbusProtocol::ArrayTrimEnd(QByteArray& arr)
{
    if (arr.size() < 3)
        return arr;
    uint func = arr.at(1);
    if(func == ReadHoldingRegisters)
    {
        int size = (arr.at(2) & 0xFF) + 5;
        if(size < arr.length())
            arr.remove(size, arr.length() - size);
    }
    return arr;
}
} // namespace protocol

