#ifndef MODBUSENCRYPT_H
#define MODBUSENCRYPT_H

#include <QObject>
#include <QDebug>
#include <QDataStream>
#include <QVector>
#include <QIODevice>
#include "protocol/modern/diffiehellman.h"
#include "protocol/modern/teacipher.h"

namespace protocol
{
struct DH_PUBLIC_KEY
{
    uint16_t SmallPrime;
    uint16_t LargePrime;
    uint16_t PubKey;
};

class ModbusEncrypt
{
public:
    ModbusEncrypt();
    DH_PUBLIC_KEY genPublicKey();
    uint32_t genSharedKey(uint32_t uSharedPubKey);
    QByteArray encrypt(const QByteArray& buff);
    QByteArray decrypt(const QByteArray& buff);

private:
    DiffieHellman diffieHellman_;
    TeaCipher teaCipher_;

};
} // namespace protocol

#endif // MODBUSENCRYPT_H
