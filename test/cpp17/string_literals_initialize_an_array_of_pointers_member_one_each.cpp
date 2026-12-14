// A string literal initializes a whole member array only when that array's
// elements are characters ([dcl.init.string]). For an array of pointers it
// is one element: std::array<const char *, 3>{"[]", "<>", "()"} (llvm
// FormatProviders.h) put "[]" against all of _M_elems, and the rest were
// "too many initializers". Char arrays keep taking the whole literal.
#include <stdio.h>
#include <array>
struct S { char n[8]; int k; };
struct W { const char *p[2]; };
template <class T> struct P {
  static int f (char c) {
    int n = 0;
    for (const char *D : std::array<const char *, 3>{"[]", "<>", "()"}) n += D[1] + (D[0] == c);
    return n;
  }
};
int main () {
  std::array<const char *, 2> a{"x", "y"};
  auto b = std::array<const char *, 2>{"p", "q"};
  S s{ "abc", 4 }; W w{ "u", "v" }; W w2{ { "m", "n" } };
  std::array<char, 4> c{ "xyz" };
  char m[2][3] = { "ab", "cd" };
  printf ("%s %s %d\n", a[1], b[0], P<int>::f ('<'));
  printf ("%s %d %s%s %s%s %s %s %s\n", s.n, s.k, w.p[0], w.p[1], w2.p[0], w2.p[1], c.data (), m[0], m[1]);
}
