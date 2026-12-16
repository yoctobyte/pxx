// libstdc++'s <cmath> float overloads call gcc's __builtin_<f>f: std::ldexp
// (float) is __builtin_ldexpf (nlohmann's to_chars.hpp), and it was "call to
// undeclared function". The float forms crtl lacks call the double one.
#include <cmath>
#include <cstdio>
int main()
{
  int e = 0;
  float m = std::frexp(6.0f, &e);
  float v[] = {std::ldexp(1.5f, 3), m, std::scalbn(0.75f, -2), std::copysign(2.0f, -1.0f),
               std::rint(2.5f), std::nearbyint(-3.5f), std::cbrt(27.0f), std::hypot(3.0f, 4.0f),
               std::exp2(5.0f), std::log10(1000.0f), std::remainder(7.0f, 2.0f),
               std::sinh(0.0f), std::tanh(0.0f), std::acosh(1.0f)};
  for (float x : v) std::printf("%g ", (double)x);
  std::printf("e=%d %g %g\n", e, (double)std::log1p(0.5f), (double)std::expm1(0.25f));
  return 0;
}
