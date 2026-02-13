#ifndef ENCRYPT_H
#define ENCRYPT_H
#include <qrsaencryption.h>
#include <QtCore>

namespace app::keygen
{
class encrypt
{
public:
    static QString decryptData(const QString &data);
    static QString encryptData(const QString &data);
};
} // namespace app::keygen

#endif // ENCRYPT_H
