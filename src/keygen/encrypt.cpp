#include "encrypt.h"

namespace
{
constexpr const char* kPublicKey =
    "ABg95LVCuqrK5U1UO3sNj7xCPGDMYnSUU42seb6+IDgVkeAIUsRBQX8tlbRyV4YvEH8TQRSzj57ZFmckCmD40DxRz6oqgDz47JvnZqX/jvorr+fn/N+1tc35l5dt9k1oztFanGQi/L6lOrWfn+/itVOlNbWZnezSaHT4ajU2abkF5QV6O9fWYTc3jXNygehPVeWttCvo342JZsggaNZ6YbznRsvHFQ9gmwGM4z2MHsciY9iFEA1JxH6M7qNHL3Wi7gGRTiifHop2HLil/63X4gGjqFrT9WvkV0eLcx2fXuoapFBU4U1oTIvne1qbpW4eME9E8/l+u1hPnIPq2rvb9w==";
constexpr const char* kPrivateKey =
    "AgLc3ZMcoZD9YGlyzhOi9EhNgdV8UnK2rJe16K22cKLD6sOVHCA/Ttpo0EDQ2mbc+0rJXwEyKl0ZExpIF1fFGLb7y9EH0033Anav7FbNdtSAzhypaaCQj2BEw/gwoR2mLeDet0BA88OyoSfYWKj1IERvF+QKxwvpPud3IlUtLgkF5QV6O9fWYTc3jXNygehPVeWttCvo342JZsggaNZ6YbznRsvHFQ9gmwGM4z2MHsciY9iFEA1JxH6M7qNHL3Wi7gGRTiifHop2HLil/63X4gGjqFrT9WvkV0eLcx2fXuoapFBU4U1oTIvne1qbpW4eME9E8/l+u1hPnIPq2rvb9w==";
}

namespace app::keygen
{
QString encrypt::decryptData(const QString &data)
{
    QRSAEncryption e(QRSAEncryption::Rsa::RSA_1024);
    QByteArray pub = QByteArray::fromBase64(QByteArray(kPublicKey));
    QByteArray _data = QByteArray::fromBase64(data.toUtf8());
    QByteArray decoded = e.decode(_data, pub);
    return QString(decoded);
}

QString encrypt::encryptData(const QString &data)
{
    QRSAEncryption e(QRSAEncryption::Rsa::RSA_1024);
    QByteArray priv = QByteArray::fromBase64(QByteArray(kPrivateKey));
    QByteArray _data = QByteArray(data.toUtf8());
    QByteArray encoded = e.encode(_data, priv);
    return QString(encoded.toBase64());
}
} // namespace app::keygen
