#ifndef APP_CORE_ACTIVATIONKEYVALIDATOR_H
#define APP_CORE_ACTIVATIONKEYVALIDATOR_H

#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace app::core
{
class ActivationKeyValidator
{
public:
    bool ReadSignedKey(const QString& activationKey, QVariantMap& keyInfo) const;

private:
    static QString NormalizeKey(QString key);
    static QString Decrypt(const QString& data);
    static QString DecompressPayload(const QByteArray& data);
};
} // namespace app::core

#endif // APP_CORE_ACTIVATIONKEYVALIDATOR_H
