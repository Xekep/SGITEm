#ifndef APP_CORE_ACTIVATIONKEYVALIDATOR_H
#define APP_CORE_ACTIVATIONKEYVALIDATOR_H

#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace app::core
{
struct ActivationValidationResult
{
    QVariantMap keyInfo;
    bool expired = false;
};

class ActivationKeyValidator
{
public:
    bool TryParse(const QString& activationKey,
                  const QByteArray& expectedHardwareId,
                  ActivationValidationResult* result) const;

private:
    static void UpdateClockGuard(bool* expired);
    static QString NormalizeKey(QString key);
    static QString Decrypt(const QString& data);
    static QString DecompressPayload(const QByteArray& data);
};
} // namespace app::core

#endif // APP_CORE_ACTIVATIONKEYVALIDATOR_H
