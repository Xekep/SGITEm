#ifndef JOURNAL_H
#define JOURNAL_H

#include <QString>
#include <QDir>
#include <QDateTime>
#include <QTextStream>


namespace app::core
{
class Journal
{
public:
    static Journal& Instance();
    bool U(uint sn, float u, float c);

private:
    const QString dir = "logs";
    Journal() {};
    Journal(const Journal&) = delete;
    Journal& operator=(const Journal&) = delete;
};
} // namespace app::core

#endif // JOURNAL_H
