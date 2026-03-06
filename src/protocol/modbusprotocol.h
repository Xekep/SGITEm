#ifndef MODBUSPROTOCOL_H
#define MODBUSPROTOCOL_H

#include <QObject>
#include <QtSerialPort>
#include <QTimer>
#include <QIODevice>
#include <QDebug>
#include <sstream>
#include <iomanip>
#include <QtEndian>
#include "protocol/modbusencrypt.h"
#include "protocol/crc16.h"
#include "device/port.h"

namespace protocol
{
enum Err { NoError, TimeoutError, CRCError, ReadError, WriteError };
enum State { NotConnected, HandShake1, HandShake2, NowConnected };

inline constexpr uint8_t kWriteMultipleHoldingRegisters = 0x10;
inline constexpr uint8_t kWriteSingleHoldingRegister = 0x06;
inline constexpr uint8_t kReadHoldingRegisters = 0x03;
inline constexpr uint8_t kException = 0x80;
inline constexpr int kModbusMinFrameSize = 5;

#define MB_FLAG_NOWAITINGRESPONSE 0b1
#define MB_FLAG_NOENCRYPTION 0b10


class ModbusProtocol : public QObject
{
    Q_OBJECT
public:
    static constexpr uint kDefaultReadTimeoutMs = 200;
    static constexpr uint kDefaultWriteTimeoutMs = 300;
    static constexpr uint kDefaultRetries = 0;

    ~ModbusProtocol();
    bool OpenProtocol(device::Port* port);
    void CloseProtocol();
    bool IsOpen();
    void SetReadTimeout(uint newTimeout);
    void SetWriteTimeout(uint newTimeout);
    void SetNumberOfRetries(uint number);
    void Read(uint16_t startAddress, uint16_t valueCount);
    void WriteSingle(uint16_t startAddress, uint16_t value, int flags = true);
    void WriteMultiple(uint16_t startAddress, const std::vector<uint16_t>& valueArr, int flags = 0);
    void Abort();
    uint Error() { return errCode; };
    uint State() { return state; };
    QByteArray Result() { return resultBuffer; };
    void Handshake(uint8_t slaveAddr);
    void SetSlaveAddr(uint8_t slaveAddr) { this->slaveAddr = slaveAddr; }

private:
    device::Port* port = nullptr;
    QByteArray responseBuffer;
    QByteArray resultBuffer;
    QByteArray request;
    QTimer timer;
    uint timerCounter = 0;
    const uint timerTimeout = 100;
    uint currentTimeout = 0;
    uint readTimeoutMs = kDefaultReadTimeoutMs;
    uint writeTimeoutMs = kDefaultWriteTimeoutMs;
    uint numberOfRetries = kDefaultRetries;
    uint errCode = NoError;
    uint currentRetry = 0;
    ModbusEncrypt encrypt;
    uint state = NotConnected;
    uint8_t slaveAddr = 0;
    void SendRequest(int flags = 0);
    void Handshake1();
    void Handshake2();
    void GenSharedKey();
    QByteArray& ArrayTrimEnd(QByteArray& arr);

private slots:
    void ReadyRead();
    void Timeout();

signals:
    void ReadFinished();
    void WriteFinished();
    void Connected(bool);
    void StateChanged(bool isOpen);

};
} // namespace protocol

#endif // MODBUSPROTOCOL_H

