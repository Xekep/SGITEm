#include "encrypt.h"

#include <QRegularExpression>

#include "crypto/zlibpayloadcodec.h"

namespace
{
QString normalizeKeyMaterial(QString value)
{
    value.remove(QRegularExpression("-----BEGIN[^-]+-----"));
    value.remove(QRegularExpression("-----END[^-]+-----"));
    value.remove(QRegularExpression("\\s+"));
    return value.trimmed();
}

bool decodeKeyMaterial(const QString& keyMaterial, QByteArray* output, QString* error)
{
    const QString normalized = normalizeKeyMaterial(keyMaterial);
    if (normalized.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Ключевой материал не задан");
        return false;
    }

    const QByteArray decoded = QByteArray::fromBase64(normalized.toUtf8());
    if (decoded.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Ключевой материал имеет неверный формат Base64");
        return false;
    }

    *output = decoded;
    return true;
}
} // namespace

namespace app::keygen
{
bool KeyCryptor::decryptData(const QString& data,
                             const QString& publicKey,
                             QString* decoded,
                             QString* error)
{
    QByteArray publicBytes;
    if (!decodeKeyMaterial(publicKey, &publicBytes, error))
        return false;

    const QByteArray encoded = QByteArray::fromBase64(data.toUtf8());
    if (encoded.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Ключ имеет неверный формат Base64");
        return false;
    }

    QRSAEncryption encryption(QRSAEncryption::Rsa::RSA_1024);
    const QByteArray plain = encryption.decode(encoded, publicBytes);
    if (plain.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось расшифровать ключ публичным ключом");
        return false;
    }

    if (decoded == nullptr)
        return true;

    return app::crypto::zlibpayloadcodec::decompressUtf8(plain, decoded, error);
}

bool KeyCryptor::encryptData(const QString& data,
                             const QString& privateKey,
                             QString* encoded,
                             QString* error)
{
    QByteArray privateBytes;
    if (!decodeKeyMaterial(privateKey, &privateBytes, error))
        return false;

    QByteArray compressed;
    if (!app::crypto::zlibpayloadcodec::compressUtf8(data, &compressed, error))
        return false;

    QRSAEncryption encryption(QRSAEncryption::Rsa::RSA_1024);
    const QByteArray cipher = encryption.encode(compressed, privateBytes);
    if (cipher.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось зашифровать данные приватным ключом");
        return false;
    }

    if (encoded != nullptr)
        *encoded = QString::fromUtf8(cipher.toBase64());
    return true;
}
} // namespace app::keygen
