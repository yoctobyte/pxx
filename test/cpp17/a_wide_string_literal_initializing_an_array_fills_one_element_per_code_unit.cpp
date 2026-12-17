// A wide string literal initializing an array fills one element per code
// unit: pxx's C stage read the narrow bytes the literal is emitted as one
// per element, so wchar_t w[6] = L"hi" had w[1] = 0 and char16_t b[] =
// u"hi" was six elements; an aggregate of wide arrays from wide literals
// was "expected C expression".
#include <cstdio>
#include <cwchar>
struct W { wchar_t w[6]; char16_t u[4]; char32_t c[3]; };
struct V { int n; W ws[2]; };
int main () {
  wchar_t a[6] = L"hi";
  char16_t b[] = u"hi";
  char32_t c[] = U"\U00010348z";
  static const wchar_t g[] = L"glob";
  W s = {L"hi", u"ok", U"x"};
  V v = {7, {{L"ab", u"cd", U"e"}, {L"fg", u"h", U"ij"}}};
  W t {L"brace", u"abc", U"pq"};
  std::printf ("%d %d %d %d %d %d %d %d\n", (int) a[1], (int) a[2], (int) b[1], (int) sizeof (b), (int) c[0], (int) c[1], (int) sizeof (c), (int) wcslen (g));
  std::printf ("%d %d %d %d %d %d %d %d %d\n", (int) s.w[1], (int) s.u[1], (int) s.c[0], (int) wcslen (s.w), v.n, (int) v.ws[1].w[1], (int) v.ws[0].u[1], (int) v.ws[1].c[1], (int) wcslen (t.w));
}
