// A parenthesized expression whose contents also read as a type-id: gcc
// machmode.h NARROWEST_INT_MODE, (scalar_int_mode (scalar_int_mode::from_int
// (class_narrowest_mode[MODE_INT]))), failed as a C-style cast ("expected a
// parameter type"). A real cast, a compound literal and (T(x)) still work.
#include <stdio.h>
const unsigned short tab[3] = {4, 5, 6};
struct sim { enum from_int { d = 9 }; int m; sim(from_int x) : m((int)x) {} };
struct pt { int a, b; };
int main() { sim x = (sim (sim::from_int (tab[1]))); long l = (long) tab[2]; int c = (int (tab[0])) + 1; pt p = (pt){1, 2};
  printf("%d %ld %d %d\n", x.m, l, c, p.b); }
