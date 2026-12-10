// equal to g++: with no class operand, an operator function is a candidate
// only if a parameter has the enumeration operand's type ([over.match.oper]/3.2):
// gcc ipa-fnsummary.cc `1 << ipa_predicate::not_inlined_condition` beside
// sreal's operator<<, optabs-query.h `(op << 20) | mode`
#include <stdio.h>
struct sreal { long v; sreal (long x = 0) : v (x) { } };
inline sreal operator<< (const sreal &a, int n) { return sreal (a.v * 1000 + n); }
inline sreal operator| (const sreal &a, const sreal &b) { return sreal (a.v + b.v + 7000); }
struct pred { enum { first = 0, not_inlined_condition = 2 }; };
enum optab { o0, o5 = 5 };
enum machine_mode { m0, m3 = 3 };
template <typename T> struct wrap { T x; };
template <typename T> wrap<T> operator| (wrap<T> a, wrap<T> b) { return a; }
int main (int argc, char **) {
  unsigned c = argc > 5 ? 0 : 1 << pred::not_inlined_condition;
  optab op = o5; machine_mode mode = m3;
  unsigned sc = (op << 20) | mode;
  printf ("%u %u\n", c, sc);
  return 0;
}
