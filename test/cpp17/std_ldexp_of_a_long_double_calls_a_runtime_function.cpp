// std::ldexp (long double) is __builtin_ldexpl, which the C stage did not
// map to a runtime function: "call to undeclared function:
// __builtin_ldexpl" (fmt format-test).
#include <cmath>
#include <cstdio>
int main () { long double x = std::ldexp (1.5L, 4); std::printf ("%g %g\n", (double) x, (double) __builtin_ldexpl (3.0L, -1)); }
