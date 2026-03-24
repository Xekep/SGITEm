#include "app/core/activationkeystore.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

namespace app::core
{
namespace
{
constexpr const char* kActivationKeyFileName = "activation.key";

QString ResolveConfigDirPath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configDir.trimmed().isEmpty())
        configDir = QDir::currentPath();

    QDir dir(configDir);
    dir.mkpath(".");
    return dir.absolutePath();
}
} // namespace

ActivationKeyStore::ActivationKeyStore()
    : fileName_(QString::fromLatin1(kActivationKeyFileName))
{
}

QString ActivationKeyStore::ReadKey() const
{
    QFile file(KeyFilePath());
    if (!file.open(QIODevice::ReadOnly | QFile::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}

bool ActivationKeyStore::SaveKey(const QString& key) const
{
    QFile file(KeyFilePath());
    if (!file.open(QIODevice::WriteOnly | QFile::Text))
        return false;

    QTextStream stream(&file);
    stream << key;
    file.close();
    return file.error() == QFile::NoError;
}

bool ActivationKeyStore::DeleteKey() const
{
    const QString keyFilePath = KeyFilePath();
    return !QFile::exists(keyFilePath) || QFile::remove(keyFilePath);
}

QString ActivationKeyStore::KeyFilePath() const
{
    return QDir(ResolveConfigDirPath()).filePath(fileName_);
}
} // namespace app::core
