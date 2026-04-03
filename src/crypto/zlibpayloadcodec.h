#ifndef ZLIBPAYLOADCODEC_H
#define ZLIBPAYLOADCODEC_H

#include <QString>
#include <QByteArray>

namespace app::crypto::zlibpayloadcodec
{
inline bool compressUtf8(const QString& text, QByteArray* compressed, QString* error = nullptr)
{
    if (compressed == nullptr)
        return false;

    const QByteArray utf8 = text.toUtf8();
    if (utf8.isEmpty()) {
        compressed->clear();
        return true;
    }

    *compressed = qCompress(utf8, 9);
    return true;
}

inline bool decompressUtf8(const QByteArray& compressed, QString* text, QString* error = nullptr)
{
    if (text == nullptr)
        return false;

    if (compressed.isEmpty()) {
        text->clear();
        return true;
    }

    const QByteArray decoded = qUncompress(compressed);
    if (decoded.isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось распаковать содержимое ключа");
        return false;
    }

    *text = QString::fromUtf8(decoded);
    return true;
}
} // namespace app::crypto::zlibpayloadcodec

#endif // ZLIBPAYLOADCODEC_H
