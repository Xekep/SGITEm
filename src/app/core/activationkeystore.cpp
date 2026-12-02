#include "app/core/activationkeystore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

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

QString LegacyProfileFilePath(const QString& key)
{
    const auto digest = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(ResolveConfigDirPath()).filePath(
        QStringLiteral("activation-hwid-%1.json").arg(QString::fromLatin1(digest)));
}

bool SaveAtomically(const QString& path, const QByteArray& bytes)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

std::optional<QStringList> ReadStringArray(const QJsonValue& value, qsizetype maxSize)
{
    if (!value.isArray())
        return std::nullopt;
    const auto array = value.toArray();
    if (array.size() > maxSize)
        return std::nullopt;
    QStringList strings;
    for (const auto entry : array)
    {
        if (!entry.isString())
            return std::nullopt;
        strings.append(entry.toString());
    }
    return strings;
}
} // namespace

ActivationKeyStore::ActivationKeyStore()
    : fileName_(QString::fromLatin1(kActivationKeyFileName))
{
}

QString ActivationKeyStore::ReadKey() const
{
    QFile file(KeyFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}

bool ActivationKeyStore::SaveKey(const QString& key) const
{
    return SaveAtomically(KeyFilePath(), key.toUtf8());
}

bool ActivationKeyStore::DeleteKey() const
{
    const QString keyFilePath = KeyFilePath();
    const auto key = ReadKey();
    if (QFile::exists(keyFilePath) && !QFile::remove(keyFilePath))
        return false;
    if (!key.isEmpty())
        QFile::remove(LegacyProfileFilePath(key));
    return true;
}

QString ActivationKeyStore::KeyFilePath() const
{
    return QDir(ResolveConfigDirPath()).filePath(fileName_);
}

std::optional<LegacyHardwareProfile> ActivationKeyStore::ReadLegacyProfile(const QString& key) const
{
    QFile file(LegacyProfileFilePath(key));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 4096)
        return std::nullopt;

    const auto object = QJsonDocument::fromJson(file.readAll()).object();
    const auto platform = ReadStringArray(object.value(QStringLiteral("platform")), 5);
    const auto adapters = ReadStringArray(object.value(QStringLiteral("adapters")), 2);
    if (!platform || platform->size() != 5 || !adapters)
        return std::nullopt;
    return LegacyHardwareProfile{*platform, *adapters};
}

bool ActivationKeyStore::SaveLegacyProfile(const QString& key, const LegacyHardwareProfile& profile) const
{
    const QJsonObject object{{QStringLiteral("platform"), QJsonArray::fromStringList(profile.platform)},
                             {QStringLiteral("adapters"), QJsonArray::fromStringList(profile.adapters)}};
    return SaveAtomically(LegacyProfileFilePath(key), QJsonDocument(object).toJson(QJsonDocument::Compact));
}
} // namespace app::core
