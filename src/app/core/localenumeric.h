#ifndef APP_CORE_LOCALENUMERIC_H
#define APP_CORE_LOCALENUMERIC_H

#include <QLocale>
#include <QString>

#include "domain/fixed.h"

namespace app::core::localenumeric
{
inline QChar decimalSeparator()
{
    const QString separator = QLocale::system().decimalPoint();
    return separator.isEmpty() ? QChar(u'.') : separator.front();
}

inline QString normalizeDecimalText(const QString& text)
{
    QString normalized = text;
    const QChar systemSeparator = decimalSeparator();
    const QChar alternateSeparator = systemSeparator == QChar(u',') ? QChar(u'.') : QChar(u',');
    normalized.replace(alternateSeparator, systemSeparator);
    return normalized;
}

inline QString canonicalDecimalText(const QString& text)
{
    QString normalized = normalizeDecimalText(text.trimmed());
    normalized.remove(QLocale::system().groupSeparator());
    normalized.remove(QChar(0x00A0));
    normalized.replace(QChar(u','), QChar(u'.'));
    return normalized;
}

inline QString formatDouble(double value, char format = 'g', int precision = 6)
{
    return normalizeDecimalText(QString::number(value, format, precision));
}

inline QString formatFixed(const numeric::fixed& value, int precision = 2)
{
    return normalizeDecimalText(QString::fromStdString(value.toString(precision)));
}

inline bool tryParseInt(const QString& text, int* outValue = nullptr)
{
    const QString normalized = normalizeDecimalText(text.trimmed());
    bool ok = false;
    const int value = QLocale::system().toInt(normalized, &ok);
    if (outValue != nullptr)
        *outValue = ok ? value : 0;
    return ok;
}

inline bool tryParseDouble(const QString& text, double* outValue = nullptr)
{
    const QString normalized = normalizeDecimalText(text.trimmed());
    bool ok = false;
    const double value = QLocale::system().toDouble(normalized, &ok);
    if (outValue != nullptr)
        *outValue = ok ? value : 0.0;
    return ok;
}

inline bool tryParseFixed(const QString& text, numeric::fixed* outValue = nullptr)
{
    try
    {
        const numeric::fixed value(canonicalDecimalText(text).toStdString());
        if (outValue != nullptr)
            *outValue = value;
        return true;
    }
    catch(...)
    {
        if (outValue != nullptr)
            *outValue = numeric::fixed(0);
        return false;
    }
}
} // namespace app::core::localenumeric

#endif // APP_CORE_LOCALENUMERIC_H
