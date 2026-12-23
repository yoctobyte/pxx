// L"..", U"..", u".." and their character literals hold one code point per
// UTF-8 source character (u"": a surrogate pair past the BMP); an escape
// stays one unit. fmt xchar-test escape_string: L"понедельник" was 22 units
#include <cstdio>
#include <cwchar>
int main () { const wchar_t *s = L"по!\xd0"; std::printf ("%zu %x %x %x\n", std::wcslen (s), (unsigned) s[0], (unsigned) s[1], (unsigned) s[3]); const char32_t *u = U"п😀"; std::printf ("%x %x\n", (unsigned) u[0], (unsigned) u[1]); const char16_t *v = u"😀€"; std::printf ("%x %x %x %zu\n", (unsigned) v[0], (unsigned) v[1], (unsigned) v[2], sizeof (u"😀")); wchar_t c = L'п'; char32_t d = U'€'; std::printf ("%x %x %zu\n", (unsigned) c, (unsigned) d, sizeof (L"п")); }
