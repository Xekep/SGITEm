#include "device/serialport.h"

namespace device
{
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
        connect(&serial, &QSerialPort::readyRead, [this]() { emit readyRead(); });
        connect(&serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
            if (error == QSerialPort::ResourceError ||
                error == QSerialPort::DeviceNotFoundError ||
                error == QSerialPort::PermissionError)
            {
                serial.close();
            }
        });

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
    serial.disconnect();
    serial.close();
}

bool SerialPort::IsOpen()
{
    return serial.isOpen();
}

void SerialPort::Send(const QByteArray& buffer)
{
    serial.write(buffer);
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
