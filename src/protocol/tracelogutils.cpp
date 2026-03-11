#include "protocol/tracelogutils.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTextStream>

namespace protocol
{
bool TraceLogUtils::Enabled()
{
    static const bool enabled = []() {
        const QByteArray value = qgetenv("SGITEM_TRACE").trimmed();
        return value == "1" || value.compare("true", Qt::CaseInsensitive) == 0 ||
               value.compare("yes", Qt::CaseInsensitive) == 0 || value.compare("on", Qt::CaseInsensitive) == 0;
    }();
    return enabled;
}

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
    if (!Enabled())
        return;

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
