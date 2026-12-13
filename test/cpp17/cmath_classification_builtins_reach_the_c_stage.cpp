// libstdc++'s <cmath> lowers std::isinf / isfinite / signbit / isless ...
// to gcc builtins, and numeric_limits<double>::infinity () to
// __builtin_huge_val (); the C stage knew only __builtin_isnan and
// __builtin_inf, so googletest's gtest-all.cc stopped at
// "call to undeclared function: __builtin_isinf". Each argument is
// evaluated once.
#include <cmath>
#include <limits>
#include <stdio.h>
static int n;
static double side (double x) { n++; return x; }
int main () {
  double inf = std::numeric_limits<double>::infinity (), nan = inf - inf, one = 1.0, nz = -0.0;
  float hf = __builtin_huge_valf ();
  printf ("%d %d %d %d %d %d %d\n", (int) std::isinf (inf), (int) std::isinf (-inf), (int) std::isinf (nan), (int) std::isinf (one),
          (int) std::isfinite (inf), (int) std::isfinite (nan), (int) std::isfinite (side (2.0)));
  printf ("%d %d %d %d %d %d %d %d\n", (int) std::isgreater (2.0, one), (int) std::isgreater (nan, one), (int) std::isgreaterequal (one, one),
          (int) std::isless (one, 2.0), (int) std::islessequal (nan, one), (int) std::islessgreater (one, 2.0),
          (int) std::isunordered (one, nan), (int) std::isunordered (one, 2.0));
  printf ("%d %d %d %d %d %d n=%d %d %d\n", (int) std::signbit (-3.5), (int) std::signbit (one), (int) std::signbit (nz), (int) std::signbit (0.0),
          (int) std::signbit (-inf), (int) std::signbit (-2.5f), n, (int) std::isinf (hf), (int) (__builtin_huge_val () == inf));
}
