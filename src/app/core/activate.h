#ifndef LICENSE_H
#define LICENSE_H

#include <QString>
#include <QFile>
#include <QDateTime>
#include <QSettings>
#include <QTextStream>
#include <QDesktopServices>
#include <QProcess>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QNetworkInterface>
#include <QSysInfo>
#include <algorithm>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QCoreApplication>
#include <qrsaencryption.h>
#include <QMessageBox>

namespace app::core
{
class Activate
{
public:
    Activate() = default;
    bool IsRegistered();
    bool CanActivateKey(const QString &_key);
    bool ActivateKey(const QString &_key);
    bool ActivateKeyFile();
    void DeleteKey();
    QByteArray GetHWID();
    QString GetOrgName();
    int GetOrgID();
    QString GetExpireDate();
    bool HasAccess(const QString &key);
    bool IsExpired();

private:
    const QString keyFileName_ = "keyfile";
    bool isRegistered_ = false;
    bool isExpired_ = false;
    QVariantMap keyInfo_;

    Activate(const Activate&) = delete;
    Activate& operator=(const Activate&) = delete;
    bool TryParseKeyInfo(const QString &activateKey, QVariantMap* parsedKeyInfo, bool* parsedExpired);
    QString ReadKeyFile();
    void SaveKeyFile(const QString &key);
    bool ParseKey(const QString &activateKey);
    QString Decrypt(const QString &data);
    QString KeyFilePath() const;
};
} // namespace app::core

#endif // LICENSE_H

