#include "keygen.h"

#include <QDateTime>
#include <QJsonValue>
#include <QRegularExpression>

#include "activation_keypair.h"

namespace app::keygen
{
namespace
{
constexpr KeyCapabilitiesMask kAllCapabilitiesMask =
    capabilityMask(KeyCapability::SerialNumber) |
    capabilityMask(KeyCapability::Thresholds) |
    capabilityMask(KeyCapability::SensorResource) |
    capabilityMask(KeyCapability::SensorType) |
    capabilityMask(KeyCapability::DeviceClass) |
    capabilityMask(KeyCapability::SystemInfo) |
    capabilityMask(KeyCapability::TempThresholds) |
    capabilityMask(KeyCapability::TempCompensation) |
    capabilityMask(KeyCapability::Calibration);
} // namespace

void KeyGenerator::SetOrganisationID(int id)
{
    organisationId = id;
}

void KeyGenerator::SetOrganisationName(const QString& orgName)
{
    organisationName = orgName;
}

void KeyGenerator::SetHWID(const QString& value)
{
    hwid = value.trimmed();
}

void KeyGenerator::SetExpireDate(const QString& date)
{
    expireDate = date;
}

void KeyGenerator::SetCapabilitiesMask(KeyCapabilitiesMask value)
{
    capabilitiesMask = value;
}

KeyCapabilitiesMask KeyGenerator::GetCapabilitiesMask() const
{
    return capabilitiesMask;
}

QString KeyGenerator::BuildKey(QString* error) const
{
    QJsonObject json;
    json["version"] = CurrentFormatVersion;
    json["caps"] = static_cast<int>(capabilitiesMask);
    json["hwid"] = hwid;
    json["orgname"] = organisationName;
    json["expiredate"] = expireDate;
    json["orgid"] = organisationId;
    json["generatedUtc"] = static_cast<qint64>(QDateTime::currentSecsSinceEpoch());

    QString encoded;
    if (!KeyCryptor::encryptData(QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)),
                                 QString::fromLatin1(activationkeys::kActivationPrivateKeyBase64),
                                 &encoded,
                                 error)) {
        return QString();
    }
    return encoded;
}

bool KeyGenerator::ParseKey(const QString& key, QString* error)
{
    QString decoded;
    if (!KeyCryptor::decryptData(key,
                                 QString::fromLatin1(activationkeys::kActivationPublicKeyBase64),
                                 &decoded,
                                 error))
        return false;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(decoded.toUtf8(), &parseError);
    if (!doc.isObject()) {
        if (error != nullptr) {
            *error = parseError.error == QJsonParseError::NoError
                ? QStringLiteral("Содержимое ключа не является JSON-объектом")
                : parseError.errorString();
        }
        return false;
    }

    const QJsonObject json = doc.object();
    const int version = json.contains("version") ? json.value("version").toInt(-1) : -1;
    if (version != CurrentFormatVersion) {
        if (error != nullptr)
            *error = QStringLiteral("Неподдерживаемая версия формата ключа");
        return false;
    }

    return parseJson(json, error);
}

int KeyGenerator::GetOrganisationID() const
{
    return organisationId;
}

QString KeyGenerator::GetOrganisationName() const
{
    return organisationName;
}

QString KeyGenerator::GetHWID() const
{
    return hwid;
}

QString KeyGenerator::GetExpireDate() const
{
    return expireDate;
}

qint64 KeyGenerator::GetGeneratedUtc() const
{
    return generatedUtc;
}

bool KeyGenerator::IsValidHwid(const QString& hwid)
{
    static const QRegularExpression expression(QStringLiteral("^[0-9a-f]{40}$"));
    return expression.match(hwid.trimmed()).hasMatch();
}

bool KeyGenerator::parseJson(const QJsonObject& json, QString* error)
{
    int capsValue = 0;
    if (!readRequiredInt(json, QStringLiteral("caps"), &capsValue, error))
        return false;
    if (capsValue < 0) {
        if (error != nullptr)
            *error = QStringLiteral("Маска возможностей в ключе не может быть отрицательной");
        return false;
    }

    capabilitiesMask = static_cast<KeyCapabilitiesMask>(capsValue);
    if ((capabilitiesMask & ~kAllCapabilitiesMask) != 0) {
        if (error != nullptr)
            *error = QStringLiteral("Маска возможностей в ключе содержит неподдерживаемые биты");
        return false;
    }

    if (!readRequiredString(json, QStringLiteral("orgname"), &organisationName, error))
        return false;
    if (!readRequiredString(json, QStringLiteral("hwid"), &hwid, error))
        return false;
    if (!readRequiredString(json, QStringLiteral("expiredate"), &expireDate, error))
        return false;
    if (!readRequiredInt(json, QStringLiteral("orgid"), &organisationId, error))
        return false;
    if (!readOptionalInt64(json, QStringLiteral("generatedUtc"), &generatedUtc, error))
        return false;

    if (!IsValidHwid(hwid)) {
        if (error != nullptr)
            *error = QStringLiteral("HWID в ключе имеет неверный формат");
        return false;
    }
    if (organisationId <= 0) {
        if (error != nullptr)
            *error = QStringLiteral("ID организации в ключе должен быть положительным");
        return false;
    }

    return true;
}

bool KeyGenerator::readRequiredString(const QJsonObject& json, const QString& key, QString* value, QString* error)
{
    if (!json.contains(key) || !json.value(key).isString()) {
        if (error != nullptr)
            *error = QStringLiteral("В ключе отсутствует корректное поле '%1'").arg(key);
        return false;
    }
    *value = json.value(key).toString();
    return true;
}

bool KeyGenerator::readRequiredInt(const QJsonObject& json, const QString& key, int* value, QString* error)
{
    if (!json.contains(key) || !json.value(key).isDouble()) {
        if (error != nullptr)
            *error = QStringLiteral("В ключе отсутствует корректное поле '%1'").arg(key);
        return false;
    }
    *value = json.value(key).toInt();
    return true;
}

bool KeyGenerator::readOptionalInt64(const QJsonObject& json, const QString& key, qint64* value, QString* error)
{
    if (value == nullptr)
        return false;

    *value = 0;
    if (!json.contains(key))
        return true;
    if (!json.value(key).isDouble()) {
        if (error != nullptr)
            *error = QStringLiteral("В ключе отсутствует корректное поле '%1'").arg(key);
        return false;
    }

    const qint64 parsedValue = json.value(key).toVariant().toLongLong();
    if (parsedValue < 0) {
        if (error != nullptr)
            *error = QStringLiteral("Время генерации ключа не может быть отрицательным");
        return false;
    }

    *value = parsedValue;
    return true;
}
} // namespace app::keygen

