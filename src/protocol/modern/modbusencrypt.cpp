#include "protocol/modern/modbusencrypt.h"

namespace protocol
{
ModbusEncrypt::ModbusEncrypt() = default;

QByteArray ModbusEncrypt::encrypt(const QByteArray& buff)
{
    return teaCipher_.Encrypt(buff);
}

QByteArray ModbusEncrypt::decrypt(const QByteArray& buff)
{
    return teaCipher_.Decrypt(buff);
}

DH_PUBLIC_KEY ModbusEncrypt::genPublicKey()
{
    const auto params = diffieHellman_.GeneratePublicParams();
    DH_PUBLIC_KEY result = {params.smallPrime, params.largePrime, params.publicKey};
    return result;
}

uint32_t ModbusEncrypt::genSharedKey(uint32_t uSharedPubKey)
{
    const uint32_t sharedKey = diffieHellman_.GenerateSharedKey(uSharedPubKey);
    teaCipher_.SetKeyFromSharedKey(sharedKey);
    return sharedKey;
}
} // namespace protocol
