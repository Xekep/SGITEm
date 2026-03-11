#ifndef ENCRYPT_H
#define ENCRYPT_H

#include <QtCore>
#include <qrsaencryption.h>

namespace app::keygen
{
class KeyCryptor
{
public:
    static bool decryptData(const QString& data,
                            const QString& publicKey,
                            QString* decoded,
                            QString* error = nullptr);
    static bool encryptData(const QString& data,
                            const QString& privateKey,
                            QString* encoded,
                            QString* error = nullptr);
};
} // namespace app::keygen

#endif // ENCRYPT_H
