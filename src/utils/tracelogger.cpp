#include "utils/tracelogger.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>

namespace utils
{
namespace
{
constexpr qint64 kMaxTraceFileBytes = 4 * 1024 * 1024;
}

bool TraceLogger::IsEnabled()
{
    static const bool enabled = []() {
        const QByteArray value = qgetenv("SGITEM_TRACE").trimmed();
        return value == "1" || value.compare("true", Qt::CaseInsensitive) == 0 ||
               value.compare("yes", Qt::CaseInsensitive) == 0 || value.compare("on", Qt::CaseInsensitive) == 0;
    }();
    return enabled;
}

QString TraceLogger::LogPath()
{
    QString logDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (logDir.isEmpty())
        logDir = QCoreApplication::applicationDirPath();
    if (!QDir(logDir).exists())
        QDir().mkpath(logDir);
    return logDir + "/sgitem-trace.log";
}

QString TraceLogger::ToHex(const QByteArray& data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QString TraceLogger::ToHexPreview(const QByteArray& data, int maxBytes)
{
    if (data.isEmpty())
        return QString();
    if (data.size() <= maxBytes)
        return ToHex(data);
    return ToHex(data.left(maxBytes)) + QString(" ...(+%1b)").arg(data.size() - maxBytes);
}

void TraceLogger::Write(const QString& channel, const QString& line)
{
    if (!IsEnabled())
        return;

    static QMutex mutex;
    QMutexLocker lock(&mutex);

    const QString logPath = LogPath();
    RotateIfNeeded(logPath);

    QFile file(logPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;

    QTextStream out(&file);
    out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
        << " [" << channel << "] " << line << '\n';
}

void TraceLogger::RotateIfNeeded(const QString& logPath)
{
    const QFileInfo logInfo(logPath);
    if (!logInfo.exists() || logInfo.size() < kMaxTraceFileBytes)
        return;

    const QString backupPath = logPath + QStringLiteral(".1");
    QFile::remove(backupPath);
    QFile::rename(logPath, backupPath);
}
} // namespace utils
