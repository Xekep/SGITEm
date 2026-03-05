#include "protocol/tracelogutils.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>

namespace protocol
{
QString TraceLogUtils::ToHex(const QByteArray& data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QString TraceLogUtils::ToHexPreview(const QByteArray& data, int maxBytes)
{
    if (data.isEmpty())
        return QString();
    if (data.size() <= maxBytes)
        return ToHex(data);
    return ToHex(data.left(maxBytes)) + QString(" ...(+%1b)").arg(data.size() - maxBytes);
}

void TraceLogUtils::TraceLog(const QString& channel, const QString& line)
{
    static QMutex mutex;
    QMutexLocker lock(&mutex);

    QString logDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (logDir.isEmpty())
        logDir = QCoreApplication::applicationDirPath();
    if (!QDir(logDir).exists())
        QDir().mkpath(logDir);

    const QString path = logDir + "/sgitem-trace.log";
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;

    QTextStream out(&file);
    out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
        << " [" << channel << "] " << line << '\n';
}
} // namespace protocol
