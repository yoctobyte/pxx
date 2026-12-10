// equal to g++: std::variant's converting assignment (v = 2.5, v = an int, a
// one-alternative variant); __exactly_once runs a constexpr function with a
// local constexpr array, and _Nth_type picks pack partial specializations
#include <variant>
#include <stdio.h>
int main () {
  int v0 = 1;
  std::variant <int, double> a; a = v0; printf ("%zu %d\n", a.index (), std::get <0> (a));
  a = 2.5; printf ("%zu %g\n", a.index (), std::get <1> (a));
  std::variant <int, long> b; b = 3L; printf ("%zu %ld\n", b.index (), std::get <1> (b));
  std::variant <double> c; c = 4.5; printf ("%zu %g\n", c.index (), std::get <0> (c));
  std::variant <int, double> d (2.5); a = 7; d = a; printf ("%zu %d\n", d.index (), std::get <0> (d));
  return 0; }
