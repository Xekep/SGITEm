#include "app/core/activationkeyvalidator.h"
#include "app/core/accesskeys.h"
#include "crypto/zlibpayloadcodec.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "activation_public_key.h"
#include <qrsaencryption.h>

namespace app::core
{
namespace
{
constexpr int kSerialNumberBit = 1 << 0;
constexpr int kThresholdsBit = 1 << 1;
constexpr int kSensorResourceBit = 1 << 2;
constexpr int kSensorTypeBit = 1 << 3;
constexpr int kDeviceClassBit = 1 << 4;
constexpr int kSystemInfoBit = 1 << 5;
constexpr int kTempThresholdsBit = 1 << 6;
constexpr int kTempCompBit = 1 << 7;
constexpr int kCalibrationBit = 1 << 8;

void applyCapabilitiesMask(QVariantMap* parsedMap)
{
    if (parsedMap == nullptr || !parsedMap->contains(QStringLiteral("caps")))
        return;

    const int caps = parsedMap->value(QStringLiteral("caps")).toInt();
    parsedMap->insert(access_keys::kSerialNumber, (caps & kSerialNumberBit) != 0);
    parsedMap->insert(access_keys::kThresholds, (caps & kThresholdsBit) != 0);
    parsedMap->insert(access_keys::kSensorResource, (caps & kSensorResourceBit) != 0);
    parsedMap->insert(access_keys::kSensorType, (caps & kSensorTypeBit) != 0);
    parsedMap->insert(access_keys::kDeviceClass, (caps & kDeviceClassBit) != 0);
    parsedMap->insert(access_keys::kSystemInfo, (caps & kSystemInfoBit) != 0);
    parsedMap->insert(access_keys::kTempThresholds, (caps & kTempThresholdsBit) != 0);
    parsedMap->insert(access_keys::kTempComp, (caps & kTempCompBit) != 0);
    parsedMap->insert(access_keys::kCalibration, (caps & kCalibrationBit) != 0);
}
} // namespace

bool ActivationKeyValidator::ReadSignedKey(const QString& activationKey, QVariantMap& keyInfo) const
{
    keyInfo.clear();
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

    keyInfo = doc.object().toVariantMap();
    applyCapabilitiesMask(&keyInfo);
    return true;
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

    return DecompressPayload(decoded);
}

QString ActivationKeyValidator::DecompressPayload(const QByteArray& data)
{
    QString decoded;
    if (!app::crypto::zlibpayloadcodec::decompressUtf8(data, &decoded, nullptr))
        return QString();
    return decoded;
}
} // namespace app::core

