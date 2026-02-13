#include "app/core/journal.h"

namespace app::core
{
Journal& Journal::Instance()
{
    static Journal singleInstance;
    return singleInstance;
}

bool Journal::U(uint sn, float u, float c)
{
    auto path = QDir(dir).filePath(QString::number(sn));

    if(!QDir(path).exists())
    {
        if(!QDir().mkpath(path))
            return false;
    }

    auto date = QDateTime::currentDateTime();

    QFile file(QDir(path).filePath(date.date().toString("dd.MM.yyyy") + ".log"));
    if (file.open(QIODevice::ReadWrite | QIODevice::Append | QFile::Text)) {
        QTextStream stream(&file);
        auto date_str = date.time().toString("hh:mm:ss");
        auto u_str = QString::number(u, 'f', 3);
        auto conc_str = QString::number(c, 'f', 3);
        QString format = "%1 - <%2 %3>";
        stream << format.arg(date_str, u_str, conc_str) << Qt::endl;
        file.close();
        return true;
    }
    return false;
}

} // namespace app::core



