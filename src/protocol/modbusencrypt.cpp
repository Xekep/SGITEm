#include "protocol/modbusencrypt.h"
#include <vector>

namespace protocol
{
ModbusEncrypt::ModbusEncrypt()
    : rng(std::random_device{}())
{

}

QByteArray ModbusEncrypt::encrypt(const QByteArray& buff)
{
    uint oCnt = ((buff.length()-1)/8) + 1;
    std::vector<uint32_t> tempBuff(oCnt * 2, 0);

    std::memcpy(tempBuff.data(), buff.data(), buff.length());

    for(uint8_t i = 0; i < oCnt; ++i)
    {
        encrypt(&tempBuff[i*2], &tempBuff[(i*2)+1]);
    }

    QByteArray result;
    QDataStream stream(&result, QIODevice::Append);
    stream.writeRawData(reinterpret_cast<const char*>(tempBuff.data()), oCnt * 8);
    return result;
}

QByteArray ModbusEncrypt::decrypt(const QByteArray& buff)
{
    uint oCnt = ((buff.length()-1)/8) + 1;
    std::vector<uint32_t> tempBuff(oCnt * 2, 0);

    std::memcpy(tempBuff.data(), buff.data(), buff.length());

    for(uint8_t i = 0; i < oCnt; ++i)
    {
        decrypt(&tempBuff[i*2], &tempBuff[(i*2)+1]);
    }

    QByteArray result;
    QDataStream stream(&result, QIODevice::Append);
    stream.writeRawData(reinterpret_cast<const char*>(tempBuff.data()), oCnt * 8);
    return result;
}

DH_PUBLIC_KEY ModbusEncrypt::genPublicKey()
{
    uint16_t SmallPrime = genPrime(2, 8);
    LargePrime = genPrime(10, 24);
    MyPrivateKey = genPrivateKey(SmallPrime);
    uint32_t TempKey = genPublicKey(MyPrivateKey, SmallPrime, LargePrime);

    uint16_t PubKey = TempKey&0xFFFF;

    DH_PUBLIC_KEY result = {SmallPrime, LargePrime, PubKey};
    return result;
}

uint32_t ModbusEncrypt::genSharedKey(uint32_t uSharedPubKey)
{
    uint32_t SharedKey = genSharedKey(MyPrivateKey, uSharedPubKey, LargePrime);
    uint8_t a = (SharedKey)&0xFF;
    uint8_t b = (SharedKey>>8)&0xFF;

    key[0] = ((b<<24)|(a<<16)|(a<<8)|(a<<0));
    key[1] = ((a<<24)|(b<<16)|(a<<8)|(a<<0));
    key[2] = ((a<<24)|(a<<16)|(b<<8)|(a<<0));
    key[3] = ((a<<24)|(a<<16)|(a<<8)|(b<<0));

    return SharedKey;
}

uint32_t ModbusEncrypt::myPow(uint32_t x, uint32_t p)
{
  if (p == 0) return 1;
  if (p == 1) return x;

  uint32_t tmp = myPow(x, p/2);
  if (p%2 == 0) return tmp * tmp;
  else return x * tmp * tmp;
}

uint16_t ModbusEncrypt::genPrime(uint16_t uiMin, uint16_t uiMax)
{
    std::uniform_int_distribution<uint16_t> dist(uiMin, static_cast<uint16_t>(uiMax - 1));
    while (true)
    {
        const uint16_t candidate = dist(rng);
        if (candidate < 2)
            continue;
        if (candidate == 2)
            return candidate;
        if ((candidate % 2) == 0)
            continue;

        bool prime = true;
        for (uint16_t d = 3; d < candidate; d = static_cast<uint16_t>(d + 2))
        {
            if ((candidate % d) == 0)
            {
                prime = false;
                break;
            }
        }
        if (prime)
            return candidate;
    }
}

uint32_t ModbusEncrypt::genPrivateKey(uint32_t ulSmallPrime)
{
    std::uniform_int_distribution<uint32_t> dist(1, ulSmallPrime);
    return dist(rng);
}

uint32_t ModbusEncrypt::genPublicKey(uint32_t ulPrivateKey, uint32_t ulSmallPrime, uint32_t ulLargePrime)
{
    return myPow(ulSmallPrime, ulPrivateKey) % ulLargePrime;
}

uint32_t ModbusEncrypt::genSharedKey(uint32_t ulPrivateKey, uint32_t ulPublicKey, uint32_t ulLargePrime)
{
    return myPow(ulPublicKey, ulPrivateKey) % ulLargePrime;
}

void ModbusEncrypt::encrypt(uint32_t* _v0, uint32_t* _v1) {
    uint32_t v0=_v0[0], v1=_v1[0], sum=0, i;           /* set up */
    uint32_t delta=0x9e3779b9;                     /* a key schedule constant */
    for (i=0; i < 32; i++) {                       /* basic cycle start */
        sum += delta;
        v0 += ((v1<<4) + key[0]) ^ (v1 + sum) ^ ((v1>>5) + key[1]);
        v1 += ((v0<<4) + key[2]) ^ (v0 + sum) ^ ((v0>>5) + key[3]);
    }                                              /* end cycle */
    _v0[0]=v0; _v1[0]=v1;
}

void ModbusEncrypt::decrypt(uint32_t* _v0, uint32_t* _v1) {
    uint32_t v0=_v0[0], v1=_v1[0], sum=0xC6EF3720, i;  /* set up */
    uint32_t delta=0x9e3779b9;                     /* a key schedule constant */
    for (i=0; i<32; i++) {                         /* basic cycle start */
        v1 -= ((v0<<4) + key[2]) ^ (v0 + sum) ^ ((v0>>5) + key[3]);
        v0 -= ((v1<<4) + key[0]) ^ (v1 + sum) ^ ((v1>>5) + key[1]);
        sum -= delta;
    }                                              /* end cycle */
    _v0[0]=v0; _v1[0]=v1;
}
} // namespace protocol
