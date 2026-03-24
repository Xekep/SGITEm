#ifndef TRACELOGGER_H
#define TRACELOGGER_H

#include <QByteArray>
#include <QString>

namespace utils
{
class TraceLogger
{
public:
    static bool IsEnabled();
    static QString LogPath();
    static QString ToHex(const QByteArray& data);
    static QString ToHexPreview(const QByteArray& data, int maxBytes = 64);
    static void Write(const QString& channel, const QString& line);

private:
    static void RotateIfNeeded(const QString& logPath);
};
} // namespace utils

#endif // TRACELOGGER_H
