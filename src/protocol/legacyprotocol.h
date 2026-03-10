#ifndef LEGACYPROTOCOL_H
#define LEGACYPROTOCOL_H

#include <QObject>
#include <QTimer>
#include <QByteArray>
#include <QString>
#include "device/port.h"

namespace protocol
{
enum LegacyErr
{
    LegacyNoError,
    LegacyTimeoutError,
    LegacyFormatError
};

class LegacyProtocol : public QObject
{
    Q_OBJECT
public:
    static constexpr uint kDefaultReadTimeoutMs = 100;
    static constexpr uint kDefaultWriteTimeoutMs = 300;
    static constexpr uint kDefaultRetries = 0;

    ~LegacyProtocol();
    bool OpenProtocol(device::Port* port);
    void CloseProtocol();
    bool IsOpen() const;
    void ReadAllData(uint8_t slaveAddr);
    void WriteAllData(uint8_t slaveAddr, const QByteArray& payload);
    void WriteTempCorr(uint8_t slaveAddr, int8_t temp);
    void ResetCalibration(uint8_t slaveAddr);
    void SetReadTimeout(uint newTimeout);
    void SetWriteTimeout(uint newTimeout);
    void SetNumberOfRetries(uint number);
    void Abort();
    uint Error() const { return errCode; }
    QByteArray Result() const { return resultBuffer; }

private:
    device::Port* port = nullptr;
    QTimer timer;
    QByteArray responseBuffer;
    QByteArray resultBuffer;
    QByteArray request;
    uint errCode = LegacyNoError;
    uint readTimeout = kDefaultReadTimeoutMs;
    uint writeTimeout = kDefaultWriteTimeoutMs;
    uint numberOfRetries = kDefaultRetries;
    uint currentRetry = 0;
    uint timerCounter = 0;
    const uint timerStep = 100;
    uint8_t requestedAddr = 0;
    bool writeMode = false;
    QByteArray writePayload;
    QString writeOpName = "none";
    QMetaObject::Connection readyReadConnection;
    QMetaObject::Connection timerConnection;

    bool TryParseFrame();
    bool TryParseWriteAck();
    void SendRequest();

private slots:
    void ReadyRead();
    void Timeout();

signals:
    void ReadFinished();
    void WriteFinished(bool success);
};
} // namespace protocol

#endif // LEGACYPROTOCOL_H
