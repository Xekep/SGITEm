#ifndef MODBUSENCRYPT_H
#define MODBUSENCRYPT_H

#include <QObject>
#include <QDebug>
#include <QDataStream>
#include <QVector>
#include <QIODevice>
#include <cstring>
#include <random>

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
    uint32_t MyPrivateKey;
    uint16_t PubKey;
    uint16_t LargePrime;
    uint32_t key[4];
    std::mt19937 rng;


    void encrypt(uint32_t* _v0, uint32_t* _v1);
    void decrypt (uint32_t* _v0, uint32_t* _v1);
    uint32_t myPow(uint32_t x, uint32_t p);
    uint16_t genPrime(uint16_t uiMin, uint16_t uiMax);
    uint32_t genPrivateKey(uint32_t ulSmallPrime);
    uint32_t genPublicKey(uint32_t ulPrivateKey, uint32_t ulSmallPrime, uint32_t ulLargePrime);
    uint32_t genSharedKey(uint32_t ulPrivateKey, uint32_t ulPublicKey, uint32_t ulLargePrime);

};
} // namespace protocol

#endif // MODBUSENCRYPT_H
