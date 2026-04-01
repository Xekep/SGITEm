#include "app/core/activationkeyvalidator.h"
#include "app/core/settings.h"

#include <QDate>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "activation_public_key.h"
#include <qrsaencryption.h>

namespace app::core
{
bool ActivationKeyValidator::TryParse(const QString& activationKey,
                                      const QByteArray& expectedHardwareId,
                                      ActivationValidationResult* result) const
{
    if (result == nullptr)
        return false;

    result->keyInfo.clear();
    result->expired = false;
    UpdateClockGuard(&result->expired);

    QString normalizedKey = NormalizeKey(activationKey);
    if (normalizedKey.isEmpty())
        return false;

    normalizedKey = Decrypt(normalizedKey);
    if (normalizedKey.isEmpty())
        return false;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(normalizedKey.toUtf8(), &parseError);
    if (doc.isNull() || !doc.isObject())
        return false;

    QVariantMap parsedMap = doc.object().toVariantMap();
    const QString hwid = parsedMap["hwid"].toString().trimmed();
    if (hwid.isEmpty())
        return false;

    const QString currentHwid = QString::fromLatin1(expectedHardwareId.toHex());
    if (hwid.compare(currentHwid, Qt::CaseInsensitive) != 0)
        return false;

    result->keyInfo = std::move(parsedMap);
    return true;
}

void ActivationKeyValidator::UpdateClockGuard(bool* expired)
{
    const QDate currentDate = QDate::currentDate();
    const bool keyExpired = Settings::loadActivationLatestDate() > currentDate;
    if (keyExpired)
    {
        if (expired != nullptr)
            *expired = true;
        return;
    }

    Settings::saveActivationLatestDate(currentDate);
    if (expired != nullptr)
        *expired = false;
}

QString ActivationKeyValidator::NormalizeKey(QString key)
{
    key.remove(QRegularExpression("-+\\s*(BEGIN|END)[^\\r\\n]*-+",
                                  QRegularExpression::CaseInsensitiveOption));
    key.remove(QRegularExpression("\\s+"));
    if (key.startsWith(QChar(0xFEFF)))
        key.remove(0, 1);
    if (key.isEmpty())
        return QString();

    static const QRegularExpression kBase64Re("^[A-Za-z0-9+/=]+$");
    if (!kBase64Re.match(key).hasMatch())
        return QString();
    if ((key.size() % 4) != 0)
        return QString();

    return key;
}

QString ActivationKeyValidator::Decrypt(const QString& data)
{
    if (data.isEmpty())
        return QString();

    const QByteArray pub = QByteArray::fromBase64(QByteArray(app::core::activationkeys::kActivationPublicKeyBase64));
    if (pub.isEmpty())
        return QString();

    QRSAEncryption encryption(QRSAEncryption::Rsa::RSA_1024);
    const auto base64 = QByteArray::fromBase64Encoding(data.toUtf8(),
                                                       QByteArray::Base64Option::AbortOnBase64DecodingErrors);
    if (!base64)
        return QString();

    const QByteArray encrypted = base64.decoded;
    if (encrypted.isEmpty())
        return QString();

    const QByteArray decoded = encryption.decode(encrypted, pub);
    if (decoded.isEmpty())
        return QString();

    return QString::fromUtf8(decoded);
}
} // namespace app::core
