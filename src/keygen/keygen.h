#ifndef KEYGEN_H
#define KEYGEN_H

#include <QDate>
#include <QJsonDocument>
#include <QJsonObject>

#include "encrypt.h"
#include "keycapabilities.h"
namespace app::keygen
{
class KeyGenerator
{
public:
    void SetOrganisationID(int id);
    void SetOrganisationName(const QString& orgName);
    void SetHWID(const QString& hwid);
    void SetExpireDate(const QString& date);
    void SetCapabilitiesMask(KeyCapabilitiesMask value);

    KeyCapabilitiesMask GetCapabilitiesMask() const;
    QString BuildKey(QString* error = nullptr) const;
    bool ParseKey(const QString& key, QString* error = nullptr);

    int GetOrganisationID() const;
    QString GetOrganisationName() const;
    QString GetHWID() const;
    QString GetExpireDate() const;
    qint64 GetGeneratedUtc() const;

    static bool IsValidHwid(const QString& hwid);

private:
    static constexpr int CurrentFormatVersion = 3;

    bool parseJson(const QJsonObject& json, QString* error);
    static bool readRequiredString(const QJsonObject& json, const QString& key, QString* value, QString* error);
    static bool readRequiredInt(const QJsonObject& json, const QString& key, int* value, QString* error);
    static bool readOptionalInt64(const QJsonObject& json, const QString& key, qint64* value, QString* error);

    QString organisationName;
    QString hwid;
    QString expireDate;
    KeyCapabilitiesMask capabilitiesMask = 0;
    int organisationId = 0;
    qint64 generatedUtc = 0;
};
} // namespace app::keygen

#endif // KEYGEN_H
