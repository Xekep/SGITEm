#ifndef TRACELOGUTILS_H
#define TRACELOGUTILS_H

#include <QByteArray>
#include <QString>

namespace protocol
{
class TraceLogUtils
{
public:
    static bool Enabled();
    static QString ToHex(const QByteArray& data);
    static QString ToHexPreview(const QByteArray& data, int maxBytes = 64);
    static void TraceLog(const QString& channel, const QString& line);
};
} // namespace protocol

#endif // TRACELOGUTILS_H
