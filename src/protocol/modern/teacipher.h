#ifndef TEACIPHER_H
#define TEACIPHER_H

#include <QByteArray>
#include <QDataStream>
#include <QIODevice>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace protocol
{
class TeaCipher
{
public:
    void SetKeyFromSharedKey(uint32_t sharedKey)
    {
        const uint8_t a = static_cast<uint8_t>(sharedKey & 0xFF);
        const uint8_t b = static_cast<uint8_t>((sharedKey >> 8) & 0xFF);

        key_[0] = (static_cast<uint32_t>(b) << 24) | (static_cast<uint32_t>(a) << 16) |
                  (static_cast<uint32_t>(a) << 8) | static_cast<uint32_t>(a);
        key_[1] = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) |
                  (static_cast<uint32_t>(a) << 8) | static_cast<uint32_t>(a);
        key_[2] = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(a) << 16) |
                  (static_cast<uint32_t>(b) << 8) | static_cast<uint32_t>(a);
        key_[3] = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(a) << 16) |
                  (static_cast<uint32_t>(a) << 8) | static_cast<uint32_t>(b);
    }

    QByteArray Encrypt(const QByteArray& input) const
    {
        return Process(input, true);
    }

    QByteArray Decrypt(const QByteArray& input) const
    {
        return Process(input, false);
    }

private:
    std::array<uint32_t, 4> key_ = {0, 0, 0, 0};

    QByteArray Process(const QByteArray& input, bool encryptMode) const
    {
        const uint32_t blockCount = static_cast<uint32_t>(((input.size() - 1) / 8) + 1);
        std::vector<uint32_t> temp(blockCount * 2, 0);
        std::memcpy(temp.data(), input.data(), input.size());

        for (uint32_t i = 0; i < blockCount; ++i)
        {
            if (encryptMode)
                EncryptBlock(&temp[i * 2], &temp[(i * 2) + 1]);
            else
                DecryptBlock(&temp[i * 2], &temp[(i * 2) + 1]);
        }

        QByteArray result;
        QDataStream stream(&result, QIODevice::Append);
        stream.writeRawData(reinterpret_cast<const char*>(temp.data()), static_cast<int>(blockCount * 8));
        return result;
    }

    void EncryptBlock(uint32_t* v0Ptr, uint32_t* v1Ptr) const
    {
        uint32_t v0 = v0Ptr[0];
        uint32_t v1 = v1Ptr[0];
        uint32_t sum = 0;
        constexpr uint32_t delta = 0x9e3779b9;
        for (uint32_t i = 0; i < 32; ++i)
        {
            sum += delta;
            v0 += ((v1 << 4) + key_[0]) ^ (v1 + sum) ^ ((v1 >> 5) + key_[1]);
            v1 += ((v0 << 4) + key_[2]) ^ (v0 + sum) ^ ((v0 >> 5) + key_[3]);
        }
        v0Ptr[0] = v0;
        v1Ptr[0] = v1;
    }

    void DecryptBlock(uint32_t* v0Ptr, uint32_t* v1Ptr) const
    {
        uint32_t v0 = v0Ptr[0];
        uint32_t v1 = v1Ptr[0];
        uint32_t sum = 0xC6EF3720;
        constexpr uint32_t delta = 0x9e3779b9;
        for (uint32_t i = 0; i < 32; ++i)
        {
            v1 -= ((v0 << 4) + key_[2]) ^ (v0 + sum) ^ ((v0 >> 5) + key_[3]);
            v0 -= ((v1 << 4) + key_[0]) ^ (v1 + sum) ^ ((v1 >> 5) + key_[1]);
            sum -= delta;
        }
        v0Ptr[0] = v0;
        v1Ptr[0] = v1;
    }
};
} // namespace protocol

#endif // TEACIPHER_H
