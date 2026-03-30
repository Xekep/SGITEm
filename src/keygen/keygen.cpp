#include "keygen.h"

#include <QJsonValue>
#include <QRegularExpression>

namespace app::keygen
{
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

void KeyGenerator::SetOptions(const QMap<Option, bool>& value)
{
    options = value;
}

const QMap<KeyGenerator::Option, bool>& KeyGenerator::GetOptions() const
{
    return options;
}

QString KeyGenerator::BuildKey(const KeyGenConfig& config, QString* error) const
{
    if (!config.canGenerateKeys()) {
        if (error != nullptr)
            *error = QStringLiteral("Не задан приватный ключ в настройках генератора");
        return QString();
    }

    QJsonObject json;
    json["version"] = CurrentFormatVersion;
    json["sn"] = options.value(SN, false);
    json["Thresholds"] = options.value(Thresholds, false);
    json["lifecounter"] = options.value(LifeCounter, false);
    json["sensortype"] = options.value(SensorType, false);
    json["deviceclass"] = options.value(DeviceClass, false);
    json["calibration"] = options.value(Calibration, false);
    json["sysinfo"] = options.value(SysInfo, false);
    json["tThresholds"] = options.value(TempThresholds, false);
    json["tcomp"] = options.value(TempCompensation, false);
    json["hwid"] = hwid;
    json["orgname"] = organisationName;
    json["expiredate"] = expireDate;
    json["orgid"] = organisationId;

    QString encoded;
    if (!KeyCryptor::encryptData(QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)),
                                 config.privateKey,
                                 &encoded,
                                 error)) {
        return QString();
    }
    return encoded;
}

bool KeyGenerator::ParseKey(const QString& key, const KeyGenConfig& config, QString* error)
{
    if (!config.canCheckKeysLocally()) {
        if (error != nullptr)
            *error = QStringLiteral("Не задан публичный ключ для локальной проверки");
        return false;
    }

    QString decoded;
    if (!KeyCryptor::decryptData(key, config.publicKey, &decoded, error))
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
    const int version = json.contains("version") ? json.value("version").toInt(-1) : 1;
    if (version != 1 && version != CurrentFormatVersion) {
        if (error != nullptr)
            *error = QStringLiteral("Неподдерживаемая версия формата ключа");
        return false;
    }

    return parseJson(json, version, error);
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

bool KeyGenerator::IsValidHwid(const QString& hwid)
{
    static const QRegularExpression expression(QStringLiteral("^[0-9a-f]{40}$"));
    return expression.match(hwid.trimmed()).hasMatch();
}

bool KeyGenerator::parseJson(const QJsonObject& json, int version, QString* error)
{
    Q_UNUSED(version);

    bool value = false;
    if (!readRequiredBool(json, QStringLiteral("sn"), &value, error))
        return false;
    options[SN] = value;
    if (!readRequiredBool(json, QStringLiteral("Thresholds"), &value, error))
        return false;
    options[Thresholds] = value;
    if (!readRequiredBool(json, QStringLiteral("lifecounter"), &value, error))
        return false;
    options[LifeCounter] = value;
    if (!readRequiredBool(json, QStringLiteral("sensortype"), &value, error))
        return false;
    options[SensorType] = value;
    if (!readRequiredBool(json, QStringLiteral("deviceclass"), &value, error))
        return false;
    options[DeviceClass] = value;
    if (!readRequiredBool(json, QStringLiteral("calibration"), &value, error))
        return false;
    options[Calibration] = value;
    if (!readRequiredBool(json, QStringLiteral("sysinfo"), &value, error))
        return false;
    options[SysInfo] = value;
    if (!readRequiredBool(json, QStringLiteral("tThresholds"), &value, error))
        return false;
    options[TempThresholds] = value;
    if (!readRequiredBool(json, QStringLiteral("tcomp"), &value, error))
        return false;
    options[TempCompensation] = value;

    if (!readRequiredString(json, QStringLiteral("orgname"), &organisationName, error))
        return false;
    if (!readRequiredString(json, QStringLiteral("hwid"), &hwid, error))
        return false;
    if (!readRequiredString(json, QStringLiteral("expiredate"), &expireDate, error))
        return false;
    if (!readRequiredInt(json, QStringLiteral("orgid"), &organisationId, error))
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

bool KeyGenerator::readRequiredBool(const QJsonObject& json, const QString& key, bool* value, QString* error)
{
    if (!json.contains(key) || !json.value(key).isBool()) {
        if (error != nullptr)
            *error = QStringLiteral("В ключе отсутствует корректное поле '%1'").arg(key);
        return false;
    }
    *value = json.value(key).toBool();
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
} // namespace app::keygen
