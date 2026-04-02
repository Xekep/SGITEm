#ifndef KEYGENBUILDPROFILE_H
#define KEYGENBUILDPROFILE_H

namespace app::keygen::buildprofile
{
#if defined(SGITEM_KEYGEN_TEST_BUILD)
inline constexpr bool kUsesEmbeddedKeys = true;
inline constexpr bool kUsesServerApi = false;
inline constexpr const char kQtApplicationName[] = "KeyGenTest";
inline constexpr const char kWindowTitle[] = "Тестовый генератор ключей";
inline constexpr const char kModeBadgeText[] = "Тестовый режим";
#else
inline constexpr bool kUsesEmbeddedKeys = false;
inline constexpr bool kUsesServerApi = true;
inline constexpr const char kQtApplicationName[] = "KeyGen";
inline constexpr const char kWindowTitle[] = "Генератор ключей";
inline constexpr const char kModeBadgeText[] = "Продовый режим";
#endif
} // namespace app::keygen::buildprofile

#endif // KEYGENBUILDPROFILE_H
