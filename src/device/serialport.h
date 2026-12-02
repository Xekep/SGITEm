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
    SerialPort();
    bool Open(const QString comPort, uint baudRate = 38400);
    bool IsOpen() override;
    void Close();
    bool Send(const QByteArray& buffer) override;
    bool FlushWrites(int timeoutMs) override;
    QByteArray ReadAll() override;
    bool WaitForReadyRead(int msecs = 300);
    bool WaitForBytesWritten(int msecs = 300);

private:
    QSerialPort serial;

signals:
    void readyRead() override;
    void OpenChanged(bool open);
};
} // namespace device

#endif // SERIALPROT_H
