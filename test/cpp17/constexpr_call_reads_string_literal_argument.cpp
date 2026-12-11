// equal to g++: a constexpr function reading a string literal through its parameter
// (a reference to the array, or a pointer) folds: in a case label, an array bound,
// a static_assert. libcody's `case S2C(u8"\t"):` (S2C returns s[0]) was left a call,
// which the C stage refused in a case label.
#include <stdio.h>
namespace Detail {
template<unsigned I>
constexpr char S2C (char const (&s)[I])
{
  static_assert (I == 2, "only single octet strings may be converted");
  return s[0];
}
}
using namespace Detail;
constexpr char first (const char *s) { return *s; }
constexpr char second (const char *s) { return *(s + 1); }
constexpr int len (const char *s) { int n = 0; while (s[n]) n++; return n; }
static_assert (len ("hello") == 5, "len");
static char buf[len ("abc") + 1];
static int kind (char c) {
  switch (c) {
    case S2C(u8"\t"): return 1;
    case S2C(u8"\n"): return 2;
    case S2C(u8"\\"): return 3;
    case first ("q"): return 4;
    case second ("xy"): return 5;
    default: return 0;
  }
}
int main () {
  printf ("%d %d %d %d %d %d %zu\n", kind ('\t'), kind ('\n'), kind ('\\'), kind ('q'), kind ('y'), kind ('x'), sizeof (buf));
  return 0;
}
