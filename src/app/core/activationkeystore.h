#ifndef APP_CORE_ACTIVATIONKEYSTORE_H
#define APP_CORE_ACTIVATIONKEYSTORE_H

#include <QString>

namespace app::core
{
class ActivationKeyStore
{
public:
    ActivationKeyStore();

    QString ReadKey() const;
    bool SaveKey(const QString& key) const;
    bool DeleteKey() const;
    QString KeyFilePath() const;

private:
    QString fileName_;
};
} // namespace app::core

#endif // APP_CORE_ACTIVATIONKEYSTORE_H
