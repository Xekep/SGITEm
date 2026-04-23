#include "keycsvexporter.h"

#include <QFile>
#include <QStringConverter>
#include <QTextStream>

#include "database.h"

namespace app::keygen
{
namespace
{
QString csvField(QString value)
{
    value.replace('"', QStringLiteral("\"\""));
    return QStringLiteral("\"%1\"").arg(value);
}
} // namespace

QString KeyCsvExporter::BuildOptionsSummary(const KeyInfo& key)
{
    QStringList options;
    if (hasCapability(key.CapabilitiesMask, KeyCapability::SerialNumber)) options << QStringLiteral("SN");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::Thresholds)) options << QStringLiteral("Пороги");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::SensorResource)) options << QStringLiteral("Ресурс");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::SensorType)) options << QStringLiteral("Тип");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::DeviceClass)) options << QStringLiteral("Класс");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::SystemInfo)) options << QStringLiteral("SysInfo");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::TempThresholds)) options << QStringLiteral("T-пороги");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::TempCompensation)) options << QStringLiteral("ТК");
    if (hasCapability(key.CapabilitiesMask, KeyCapability::Calibration)) options << QStringLiteral("Градуировка");
    return options.join(QStringLiteral(", "));
}

bool KeyCsvExporter::Export(const QString& filePath,
                            const std::vector<KeyInfo>& keys,
                            const QVector<int>& sourceRows,
                            QString* error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
    {
        if (error != nullptr)
            *error = QStringLiteral("Не удалось открыть файл для экспорта");
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << "\xEF\xBB\xBF";
    stream << "KeyID;Статус;HWID;Истекает;Сгенерирован;Комментарий;Опции\n";

    for (const int sourceRow : sourceRows)
    {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(keys.size()))
            continue;

        const auto& keyInfo = keys.at(sourceRow);
        stream << keyInfo.KeyID << ';'
               << csvField(keyInfo.StatusText.isEmpty()
                               ? (keyInfo.Revoked ? QStringLiteral("Отозван") : QStringLiteral("Активен"))
                               : keyInfo.StatusText) << ';'
               << csvField(keyInfo.HWID) << ';'
               << csvField(keyInfo.Expire ? keyInfo.ExpireDate : QStringLiteral("Никогда")) << ';'
               << csvField(keyInfo.CreateDate) << ';'
               << csvField(keyInfo.Comment) << ';'
               << csvField(BuildOptionsSummary(keyInfo)) << '\n';
    }

    if (error != nullptr)
        error->clear();
    return true;
}
} // namespace app::keygen
