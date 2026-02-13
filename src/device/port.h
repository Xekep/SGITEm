#ifndef PORT_H
#define PORT_H

#include <QByteArray>
#include <QObject>

namespace device
{
class Port : public QObject
{
public:
    virtual ~Port(){};
    virtual bool IsOpen() = 0;
    virtual void Send(const QByteArray& buffer) = 0;
    virtual QByteArray ReadAll() = 0;
   // virtual bool WaitForBytesWritten(int msecs = 300) = 0;
signals:
    virtual void readyRead() = 0;

};
} // namespace device

#endif // PORT_H
