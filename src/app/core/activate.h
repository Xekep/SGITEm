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
    static Activate& Instance();
    bool IsRegistered() { return registered; }
    bool ActivateKey(const QString &_key);
    bool ActivateKeyFile();
    void DeleteKey();
    QByteArray GetHWID();
    QString GetOrgName();
    int GetOrgID();
    QString GetExpireDate();
    bool HasAccess(const QString &key);
    bool GetKeyInfo(const QString &parameter);
    bool IsExpired();

private:
    const QString keyFile = "keyfile";
    bool registered = false;
    bool expired = false;
    QVariantMap keyInfo;

    Activate() {};
    Activate(const Activate&) = delete;
    Activate& operator=(const Activate&) = delete;
    QString ReadKeyFile();
    void SaveKeyFile(const QString &key);
    bool ParseKey(const QString &activateKey);
    QString Decrypt(const QString &data);
    QString KeyFilePath() const;
};
} // namespace app::core

#endif // LICENSE_H
