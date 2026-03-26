#include "app/ui/services/trendcsvexporter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

#include "protocol/model/sgitempayload.h"

namespace app::ui::services
{
namespace
{
QString DefaultExportDirectory()
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (directory.isEmpty())
        directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (directory.isEmpty())
        directory = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (directory.isEmpty())
        directory = QDir::homePath();
    return directory;
}
} // namespace

QString TrendCsvExporter::DefaultFileName(int deviceAddr, int sensorType, uint serial)
{
    const QString sensorCode = (sensorType == FLAG_CO_TYPE) ? QStringLiteral("CO") : QStringLiteral("CH4");
    const QString fileName = (serial > 0)
        ? QCoreApplication::translate("TrendCsvExporter", "Тренд датчика %1 %2 (SN %3).csv")
              .arg(sensorCode)
              .arg(deviceAddr)
              .arg(serial)
        : QCoreApplication::translate("TrendCsvExporter", "Тренд датчика %1 %2 (SN неизвестен).csv")
              .arg(sensorCode)
              .arg(deviceAddr);

    return QDir(DefaultExportDirectory()).filePath(fileName);
}

bool TrendCsvExporter::Export(const QVector<app::ui::trend::TrendSample>& samples, const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;

    auto csvEscape = [](QString value) {
        value.replace('"', "\"\"");
        return "\"" + value + "\"";
    };
    auto formatCsvNumber = [](double value) {
        QString text = QString::number(value, 'f', 6);
        text.replace('.', ',');
        return text;
    };

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << csvEscape(QStringLiteral("Time"))
        << ';' << csvEscape(QStringLiteral("C"))
        << ';' << csvEscape(QStringLiteral("U"))
        << '\n';

    for (const app::ui::trend::TrendSample& sample : samples)
    {
        out << csvEscape(sample.time.toString(QStringLiteral("dd.MM.yyyy HH:mm:ss.zzz")))
            << ';' << csvEscape(formatCsvNumber(sample.concentration))
            << ';' << csvEscape(formatCsvNumber(sample.voltage))
            << '\n';
    }

    return out.status() == QTextStream::Ok;
}
} // namespace app::ui::services
