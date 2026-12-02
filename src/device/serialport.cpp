#include "device/serialport.h"

#include <QDeadlineTimer>

namespace device
{
SerialPort::SerialPort()
{
    connect(&serial, &QSerialPort::readyRead, this, &SerialPort::readyRead);
    connect(&serial, &QSerialPort::aboutToClose, this, [this]() { emit OpenChanged(false); });
    connect(&serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error == QSerialPort::ResourceError ||
            error == QSerialPort::DeviceNotFoundError ||
            error == QSerialPort::PermissionError)
        {
            serial.close();
        }
    });
}

bool SerialPort::Open(const QString comPort, uint baudRate)
{
    serial.setPortName(comPort);
    serial.setBaudRate(baudRate);
    serial.setDataBits(QSerialPort::Data8);
    serial.setStopBits(QSerialPort::OneStop);
    serial.setParity(QSerialPort::EvenParity);
    serial.setFlowControl(QSerialPort::NoFlowControl);
    if (serial.open(QIODevice::ReadWrite))
    {
        emit OpenChanged(true);
        return true;
    }
    return false;
}

SerialPort::~SerialPort()
{
    Close();
}

void SerialPort::Close()
{
    serial.close();
}

bool SerialPort::IsOpen()
{
    return serial.isOpen();
}

bool SerialPort::Send(const QByteArray& buffer)
{
    return serial.isOpen() && serial.write(buffer) == buffer.size();
}

bool SerialPort::FlushWrites(int timeoutMs)
{
    const QDeadlineTimer deadline(timeoutMs, Qt::PreciseTimer);
    while (serial.bytesToWrite() > 0)
    {
        const auto remaining = deadline.remainingTime();
        if (remaining <= 0 || !serial.waitForBytesWritten(static_cast<int>(remaining)))
            return false;
    }
    return serial.isOpen();
}

QByteArray SerialPort::ReadAll()
{
    return serial.readAll();
}

bool SerialPort::WaitForReadyRead(int msecs)
{
    return serial.waitForReadyRead(msecs);
}

bool SerialPort::WaitForBytesWritten(int msecs)
{
    return serial.waitForBytesWritten(msecs);
}
} // namespace device
