#ifndef KEYGENBUILDPROFILE_H
#define KEYGENBUILDPROFILE_H

namespace app::keygen::buildprofile
{
#if defined(SGITEM_KEYGEN_TEST_BUILD)
inline constexpr bool kUsesEmbeddedKeys = true;
inline constexpr bool kUsesServerApi = false;
inline constexpr const char kQtApplicationName[] = "KeyGenTest";
inline constexpr const char kWindowTitle[] = u8"Тестовый генератор ключей";
inline constexpr const char kModeBadgeText[] = u8"Тестовый режим";
#else
inline constexpr bool kUsesEmbeddedKeys = false;
inline constexpr bool kUsesServerApi = true;
inline constexpr const char kQtApplicationName[] = "KeyGen";
inline constexpr const char kWindowTitle[] = u8"Генератор ключей";
inline constexpr const char kModeBadgeText[] = u8"Продовый режим";
#endif
} // namespace app::keygen::buildprofile

#endif // KEYGENBUILDPROFILE_H
