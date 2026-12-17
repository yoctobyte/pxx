// A wide string literal is emitted as its code units at the element's
// width with a whole terminator, and U"..." is an array of char32_t: the
// units went out as 4-byte groups, so u"ab" read as 'a', 0 and L"abc" had
// no wide terminator (std::wstring (L"abc").size () was 10), and U"x" was
// typed wchar_t, so U"\"" + std::u32string (n, U'a') had no viable
// operator+ (nlohmann unit-class_parser).
#include <cstdio>
#include <cwchar>
#include <string>
#include <type_traits>
int main () {
  std::wstring c = L"w" + std::wstring (1, L'z');
  std::wstring d (L"abc");
  std::u16string e (u"abcd");
  std::u32string f = U"\"" + std::u32string (3, U'a');
  const char16_t *p = u"xyz";
  const char32_t *q = U"pq";
  std::printf ("%d %d %d %d %d %d %d %d\n", (int) c.size (), (int) d.size (), (int) std::char_traits<wchar_t>::length (L"hello"),
               (int) e.size (), (int) f.size (), (int) p[2], (int) q[1], (int) wcslen (L"four"));
  std::printf ("%d %d %d %d %d\n", (int) sizeof (L"ab"), (int) sizeof (u"ab"), (int) sizeof (U"ab"), (int) (d == L"abc") + (int) (e[3] == u'd'),
               (int) std::is_same<decltype (U"x"), const char32_t (&)[2]>::value);
}
