#include "app/core/activate.h"

namespace app::core
{
namespace
{
constexpr bool kDebugFullAccess =
#ifndef NDEBUG
    true;
#else
    false;
#endif
}

bool Activate::IsRegistered()
{
    if (kDebugFullAccess)
        return true;
    return isRegistered_;
}

bool Activate::ActivateKey(const QString &key)
{
    if (ParseKey(key))
        SaveKeyFile(key);
    return isRegistered_;
}

bool Activate::CanActivateKey(const QString &key)
{
    QVariantMap parsedKeyInfo;
    bool parsedExpired = false;
    return TryParseKeyInfo(key, &parsedKeyInfo, &parsedExpired);
}

bool Activate::ActivateKeyFile()
{
    QString activateKey = ReadKeyFile();

    if (activateKey.isEmpty())
    {
        return false;
    }

    ParseKey(activateKey);
    return isRegistered_;
}

bool Activate::ParseKey(const QString &activateKey)
{
    QVariantMap parsedKeyInfo;
    bool parsedExpired = false;
    if (!TryParseKeyInfo(activateKey, &parsedKeyInfo, &parsedExpired))
        return false;

    keyInfo_ = std::move(parsedKeyInfo);
    isExpired_ = parsedExpired;
    isRegistered_ = true;
    return true;
}

bool Activate::TryParseKeyInfo(
    const QString &activateKey, QVariantMap* parsedKeyInfo, bool* parsedExpired)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "sgitem", "activation");
    QVariant value = settings.value("latest");
    if (!value.isValid())
        value = settings.value("lastest", QVariant(QDate::currentDate()));
    if (value.toDate() <= QDate::currentDate())
    {
        settings.setValue("latest", QDate::currentDate());
        settings.remove("lastest");
        if (parsedExpired != nullptr)
            *parsedExpired = false;
    }
    else
    {
        if (parsedExpired != nullptr)
            *parsedExpired = true;
    }

    QString normalizedKey = activateKey;
    normalizedKey.remove(QRegularExpression("-+\\s*(BEGIN|END)[^\\r\\n]*-+",
                                   QRegularExpression::CaseInsensitiveOption));
    normalizedKey.remove(QRegularExpression("\\s+"));
    if (normalizedKey.startsWith(QChar(0xFEFF)))
        normalizedKey.remove(0, 1);
    if (normalizedKey.isEmpty())
        return false;

    static const QRegularExpression kBase64Re("^[A-Za-z0-9+/=]+$");
    if (!kBase64Re.match(normalizedKey).hasMatch())
        return false;
    if ((normalizedKey.size() % 4) != 0)
        return false;

    normalizedKey = Decrypt(normalizedKey);

    QJsonParseError parseError;
    auto doc = QJsonDocument::fromJson(normalizedKey.toUtf8(), &parseError);
    if (doc.isNull())
        return false;
    if (!doc.isObject())
        return false;

    QVariantMap parsedMap = doc.object().toVariantMap();

    QString hwid = parsedMap["hwid"].toString().trimmed();
    if (hwid.isEmpty())
        return false;

    const QString currentHwid = QString::fromLatin1(GetHWID().toHex());
    if (hwid.compare(currentHwid, Qt::CaseInsensitive) != 0)
        return false;

    if (parsedKeyInfo != nullptr)
        *parsedKeyInfo = std::move(parsedMap);
    return true;
}

QString Activate::GetExpireDate()
{
    return keyInfo_["expiredate"].toString();
}

int Activate::GetOrgID()
{
   return keyInfo_["orgid"].toInt();
}

QString Activate::ReadKeyFile()
{
    QString result;
    QFile f(KeyFilePath());
    if (f.open(QIODevice::ReadOnly | QFile::Text)) {
        result = f.readAll();
    }
    return result;
}

void Activate::SaveKeyFile(const QString &key)
{
    QFile f(KeyFilePath());
    if (f.open(QIODevice::WriteOnly)) {
        QTextStream stream(&f);
        stream << key;
        f.close();
    }
}

void Activate::DeleteKey()
{
    QFile(KeyFilePath()).remove();
    isRegistered_ = false;
}

QByteArray Activate::GetHWID()
{
    QStringList hwParts;
    hwParts << "SGITEm";
    hwParts << QSysInfo::kernelType();
    hwParts << QSysInfo::kernelVersion();
    hwParts << QSysInfo::productType();
    hwParts << QSysInfo::productVersion();
    hwParts << QSysInfo::currentCpuArchitecture();

    const QByteArray machineId = QSysInfo::machineUniqueId();
    if (!machineId.isEmpty())
        hwParts << QString::fromLatin1(machineId.toHex());

    QList<QString> macAddresses;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces())
    {
        if (iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;

        const QString mac = iface.hardwareAddress().trimmed().toUpper();
        if (mac.isEmpty() || mac == "00:00:00:00:00:00")
            continue;

        macAddresses.push_back(mac);
    }

    std::sort(macAddresses.begin(), macAddresses.end());
    const int maxMacs = std::min(2, static_cast<int>(macAddresses.size()));
    for (int i = 0; i < maxMacs; ++i)
        hwParts << macAddresses.at(i);

    const QString hw = hwParts.join("|");
    return QCryptographicHash::hash(hw.toUtf8(), QCryptographicHash::Sha1);
}

QString Activate::Decrypt(const QString &data)
{
    unsigned char _pub[] = {
            0x00, 0x18, 0x3d, 0xe4, 0xb5, 0x42, 0xba, 0xaa, 0xca, 0xe5, 0x4d, 0x54, 0x3b, 0x7b, 0x0d, 0x8f,
            0xbc, 0x42, 0x3c, 0x60, 0xcc, 0x62, 0x74, 0x94, 0x53, 0x8d, 0xac, 0x79, 0xbe, 0xbe, 0x20, 0x38,
            0x15, 0x91, 0xe0, 0x08, 0x52, 0xc4, 0x41, 0x41, 0x7f, 0x2d, 0x95, 0xb4, 0x72, 0x57, 0x86, 0x2f,
            0x10, 0x7f, 0x13, 0x41, 0x14, 0xb3, 0x8f, 0x9e, 0xd9, 0x16, 0x67, 0x24, 0x0a, 0x60, 0xf8, 0xd0,
            0x3c, 0x51, 0xcf, 0xaa, 0x2a, 0x80, 0x3c, 0xf8, 0xec, 0x9b, 0xe7, 0x66, 0xa5, 0xff, 0x8e, 0xfa,
            0x2b, 0xaf, 0xe7, 0xe7, 0xfc, 0xdf, 0xb5, 0xb5, 0xcd, 0xf9, 0x97, 0x97, 0x6d, 0xf6, 0x4d, 0x68,
            0xce, 0xd1, 0x5a, 0x9c, 0x64, 0x22, 0xfc, 0xbe, 0xa5, 0x3a, 0xb5, 0x9f, 0x9f, 0xef, 0xe2, 0xb5,
            0x53, 0xa5, 0x35, 0xb5, 0x99, 0x9d, 0xec, 0xd2, 0x68, 0x74, 0xf8, 0x6a, 0x35, 0x36, 0x69, 0xb9,
            0x05, 0xe5, 0x05, 0x7a, 0x3b, 0xd7, 0xd6, 0x61, 0x37, 0x37, 0x8d, 0x73, 0x72, 0x81, 0xe8, 0x4f,
            0x55, 0xe5, 0xad, 0xb4, 0x2b, 0xe8, 0xdf, 0x8d, 0x89, 0x66, 0xc8, 0x20, 0x68, 0xd6, 0x7a, 0x61,
            0xbc, 0xe7, 0x46, 0xcb, 0xc7, 0x15, 0x0f, 0x60, 0x9b, 0x01, 0x8c, 0xe3, 0x3d, 0x8c, 0x1e, 0xc7,
            0x22, 0x63, 0xd8, 0x85, 0x10, 0x0d, 0x49, 0xc4, 0x7e, 0x8c, 0xee, 0xa3, 0x47, 0x2f, 0x75, 0xa2,
            0xee, 0x01, 0x91, 0x4e, 0x28, 0x9f, 0x1e, 0x8a, 0x76, 0x1c, 0xb8, 0xa5, 0xff, 0xad, 0xd7, 0xe2,
            0x01, 0xa3, 0xa8, 0x5a, 0xd3, 0xf5, 0x6b, 0xe4, 0x57, 0x47, 0x8b, 0x73, 0x1d, 0x9f, 0x5e, 0xea,
            0x1a, 0xa4, 0x50, 0x54, 0xe1, 0x4d, 0x68, 0x4c, 0x8b, 0xe7, 0x7b, 0x5a, 0x9b, 0xa5, 0x6e, 0x1e,
            0x30, 0x4f, 0x44, 0xf3, 0xf9, 0x7e, 0xbb, 0x58, 0x4f, 0x9c, 0x83, 0xea, 0xda, 0xbb, 0xdb, 0xf7
    };

    if (data.isEmpty())
        return QString();

    const QByteArray pub = QByteArray::fromRawData((const char*)_pub, sizeof(_pub));
    QRSAEncryption e(QRSAEncryption::Rsa::RSA_1024);
    const auto b64 = QByteArray::fromBase64Encoding(data.toUtf8(),
                                                     QByteArray::Base64Option::AbortOnBase64DecodingErrors);
    if (!b64)
        return QString();

    const QByteArray encrypted = b64.decoded;
    if (encrypted.isEmpty())
        return QString();

    const QByteArray decoded = e.decode(encrypted, pub);
    if (decoded.isEmpty())
        return QString();

    return QString::fromUtf8(decoded);
}

QString Activate::KeyFilePath() const
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(keyFileName_);
}

QString Activate::GetOrgName()
{
    if (!isRegistered_) return QString();

    return keyInfo_["orgname"].toString();
}

bool Activate::HasAccess(const QString &key)
{
    Q_UNUSED(key)
    if (kDebugFullAccess)
        return true;

    if (!isRegistered_ || IsExpired()) return false;

    return keyInfo_[key].toBool();
}

bool Activate::IsExpired()
{
    if (kDebugFullAccess)
        return false;

    QString date = keyInfo_["expiredate"].toString();
    if (date.isEmpty()) return false;
    if (isExpired_) return true;
    QDate expireDate = QDate::fromString(date, "dd-MM-yyyy");
    return QDate::currentDate() > expireDate;
}

} // namespace app::core







