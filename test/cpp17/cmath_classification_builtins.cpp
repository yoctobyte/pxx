// libstdc++'s <cmath> implements std::isfinite, std::isinf, std::isnormal
// and std::fpclassify with gcc builtins; pxx's C stage knew only
// __builtin_isnan, so jsoncpp's json_writer/json_value stopped at
// `call to undeclared function: __builtin_isfinite` / `__builtin_fpclassify`.
// A float subnormal must classify as subnormal (it widens to a normal double).
// quiet_NaN () is __builtin_nan (""): a constant, payload from its string.
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <limits>
static int calls;
static double once (double v) { ++calls; return v; }
int main () {
  double inf = std::numeric_limits<double>::infinity (), nan = std::numeric_limits<double>::quiet_NaN ();
  double vals[] = { 0.0, -0.0, 1.5, -2.0, DBL_MIN, DBL_MIN / 4, -DBL_MIN / 4, DBL_MAX, inf, -inf, nan };
  for (double v : vals)
    printf ("%d%d%d%d ", (int) std::isfinite (v), (int) std::isinf (v), (int) std::isnormal (v), std::fpclassify (v));
  float fs[] = { FLT_MIN, FLT_MIN / 8, 3.0f, std::numeric_limits<float>::infinity () };
  for (float f : fs) printf ("%d%d ", std::fpclassify (f), (int) std::isnormal (f));
  int c = std::fpclassify (once (2.0)) + std::isfinite (once (1.0));
  union { double d; unsigned long long u; } n0, n1; n0.d = __builtin_nan (""); n1.d = __builtin_nan ("0x15");
  printf ("%llx %llx %d ", n0.u, n1.u, (int) std::isnan (std::numeric_limits<float>::quiet_NaN ()));
  printf ("| %d %d %d\n", __builtin_isinf_sign (-inf), __builtin_isinf_sign (inf) + __builtin_isinf_sign (3.0), calls * 10 + c);
}
