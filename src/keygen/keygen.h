#ifndef KEYGEN_H
#define KEYGEN_H

#include <QDate>
#include <QMap>
#include <QJsonDocument>
#include <QJsonObject>

#include "encrypt.h"
#include "keygenconfig.h"

namespace app::keygen
{
class KeyGenerator
{
public:
    enum Option {
        SN,
        Thresholds,
        LifeCounter,
        SensorType,
        DeviceClass,
        Calibration,
        SysInfo,
        TempThresholds,
        TempCompensation
    };

    void SetOrganisationID(int id);
    void SetOrganisationName(const QString& orgName);
    void SetHWID(const QString& hwid);
    void SetExpireDate(const QString& date);
    void SetOptions(const QMap<Option, bool>& value);

    const QMap<Option, bool>& GetOptions() const;
    QString BuildKey(const KeyGenConfig& config, QString* error = nullptr) const;
    bool ParseKey(const QString& key, const KeyGenConfig& config, QString* error = nullptr);

    int GetOrganisationID() const;
    QString GetOrganisationName() const;
    QString GetHWID() const;
    QString GetExpireDate() const;

    static bool IsValidHwid(const QString& hwid);

private:
    static constexpr int CurrentFormatVersion = 2;

    bool parseJson(const QJsonObject& json, int version, QString* error);
    static bool readRequiredBool(const QJsonObject& json, const QString& key, bool* value, QString* error);
    static bool readRequiredString(const QJsonObject& json, const QString& key, QString* value, QString* error);
    static bool readRequiredInt(const QJsonObject& json, const QString& key, int* value, QString* error);

    QString organisationName;
    QString hwid;
    QString expireDate;
    QMap<Option, bool> options;
    int organisationId = 0;
};
} // namespace app::keygen

#endif // KEYGEN_H
