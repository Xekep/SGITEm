#ifndef APP_CORE_UTF8TEXT_H
#define APP_CORE_UTF8TEXT_H

#include <QString>

namespace app::core::utf8
{
inline QString u8s(const char* sourceText)
{
    return QString::fromUtf8(sourceText);
}

#if defined(__cpp_char8_t)
inline QString u8s(const char8_t* sourceText)
{
    return QString::fromUtf8(reinterpret_cast<const char*>(sourceText));
}
#endif
} // namespace app::core::utf8

#endif // APP_CORE_UTF8TEXT_H
