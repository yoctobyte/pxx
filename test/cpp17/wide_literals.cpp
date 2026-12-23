// wide string literals are aligned arrays of their units: glibc's wcslen and
// wmemchr read aligned words
#include <cstdio>
#include <cwchar>
#include <string>
#include <string_view>
struct R { const wchar_t *p; int k; };
static const wchar_t *const tab[] = { L"[a-z]", L"", L"q", L"\x1f600z", L"ab" L"cd" };
static const R recs[] = { { L"one", 1 }, { L"three", 3 } };
constexpr const char16_t *u = u"x\u00e9y";
const char32_t *U = U"\U0001f600!";
wchar_t arr[] = L"[ab"; char16_t arr16[8] = u"hi"; const wchar_t two[2][4] = { L"ab", L"xyz" };
constexpr std::wstring_view sv = L"view";
template <class T> std::size_t len (const T *s) { return std::char_traits<T>::length (s); }
inline const wchar_t *f (int i) { static const wchar_t *const t[] = { L"f0", L"f1xx" }; return t[i]; }
constexpr int at (const wchar_t *s, int i) { return s[i]; }
static_assert (at (L"abc", 1) == 'b');
int main ()
{
  long bad = 0;
  for (auto p : tab) { std::printf ("%zu ", std::wcslen (p)); for (auto q = p; *q; q++) std::printf ("%x ", (unsigned) *q); bad |= (long) p & 3; }
  for (auto &r : recs) { std::printf ("%zu%d ", std::wcslen (r.p), r.k); bad |= (long) r.p & 3; }
  std::printf ("%zu %zu %x %x\n", len (u), len (U), u[1], (unsigned) U[0]);
  std::printf ("%zu %zu %zu %zu %x%x %x\n", sizeof arr, sizeof arr16, sizeof two, sizeof L"[ab", arr[2], arr16[1], two[1][2]);
  wchar_t loc[] = L"local"; const wchar_t *l = L"[^x]+"; wchar_t big[10] = L"z";
  std::printf ("%zu %zu %zu %zu %d %zu\n", sizeof loc, std::wcslen (loc), std::wcslen (l), std::wcslen (f (1)), big[9], sv.size ());
  std::printf ("%d %d\n", (int) (std::wmemchr (l, L']', 5) - l), (int) (std::wstring (L"[a-z]+") == std::wstring (L"[a-z]") + L'+'));
  std::printf ("%d %ld %zu\n", std::wcscmp (L"abc", L"abd") < 0, bad, std::wstring (L"[a-z]").find (L"-z"));
  for (wchar_t c : L"ra") std::printf ("%x ", (unsigned) c);
  std::printf ("%x %x %zu\n", *L"k", L"klm"[2], std::u16string (u"abc").size () + std::u32string (U"abcd").size ());
}
