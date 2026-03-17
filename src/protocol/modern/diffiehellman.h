#ifndef DIFFIEHELLMAN_H
#define DIFFIEHELLMAN_H

#include <cstdint>
#include <random>

namespace protocol
{
class DiffieHellman
{
public:
    struct PublicParams
    {
        uint16_t smallPrime = 0;
        uint16_t largePrime = 0;
        uint16_t publicKey = 0;
    };

    DiffieHellman()
        : rng_(std::random_device{}())
    {
    }

    PublicParams GeneratePublicParams()
    {
        const uint16_t smallPrime = GeneratePrime(2, 8);
        largePrime_ = GeneratePrime(10, 24);
        privateKey_ = GeneratePrivateKey(smallPrime);
        const uint32_t pub = GeneratePublicKey(privateKey_, smallPrime, largePrime_);
        PublicParams params;
        params.smallPrime = smallPrime;
        params.largePrime = largePrime_;
        params.publicKey = static_cast<uint16_t>(pub & 0xFFFF);
        return params;
    }

    uint32_t GenerateSharedKey(uint32_t peerPublicKey) const
    {
        return GenerateSharedKey(privateKey_, peerPublicKey, largePrime_);
    }

private:
    uint32_t privateKey_ = 0;
    uint16_t largePrime_ = 0;
    std::mt19937 rng_;

    static uint32_t Pow(uint32_t x, uint32_t p)
    {
        if (p == 0)
            return 1;
        if (p == 1)
            return x;
        const uint32_t tmp = Pow(x, p / 2);
        if ((p % 2) == 0)
            return tmp * tmp;
        return x * tmp * tmp;
    }

    uint16_t GeneratePrime(uint16_t min, uint16_t max)
    {
        std::uniform_int_distribution<uint16_t> dist(min, static_cast<uint16_t>(max - 1));
        while (true)
        {
            const uint16_t candidate = dist(rng_);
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

    uint32_t GeneratePrivateKey(uint32_t smallPrime)
    {
        std::uniform_int_distribution<uint32_t> dist(1, smallPrime);
        return dist(rng_);
    }

    static uint32_t GeneratePublicKey(uint32_t privateKey, uint32_t smallPrime, uint32_t largePrime)
    {
        return Pow(smallPrime, privateKey) % largePrime;
    }

    static uint32_t GenerateSharedKey(uint32_t privateKey, uint32_t publicKey, uint32_t largePrime)
    {
        return Pow(publicKey, privateKey) % largePrime;
    }
};
} // namespace protocol

#endif // DIFFIEHELLMAN_H
