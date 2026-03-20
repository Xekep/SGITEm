#ifndef SERIALPROT_H
#define SERIALPROT_H

#include <QtSerialPort>
#include <QByteArray>
#include <QObject>
#include <QtDebug>
#include "device/port.h"

namespace device
{
class SerialPort : public Port
{
    Q_OBJECT
public:
    ~SerialPort();
    SerialPort() {};
    bool Open(const QString comPort, uint baudRate = 38400);
    bool IsOpen();
    void Close();
    void Send(const QByteArray& buffer);
    QByteArray ReadAll();
    bool WaitForReadyRead(int msecs = 300);
    bool WaitForBytesWritten(int msecs = 300);

private:
    QSerialPort serial;

signals:
    void readyRead();
};
} // namespace device

#endif // SERIALPROT_H
