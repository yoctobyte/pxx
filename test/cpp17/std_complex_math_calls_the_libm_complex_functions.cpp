// libstdc++'s <complex> writes std::abs, arg, sqrt, exp, log, pow and the
// trigonometric and hyperbolic functions of complex<float> and
// complex<double> as gcc's __builtin_c<fn>[f] (__z.__rep ()). pxx had none of
// them ("call to undeclared function: __builtin_cabs"); they are libm's
// cabs, csqrt, ... now, the _Complex values passed as gcc passes them.
#include <complex>
#include <cstdio>

static void show (const char *what, std::complex<double> v) { std::printf ("%-6s %.6f %.6f\n", what, v.real (), v.imag ()); }

int main () {
  std::complex<double> z (3, -4), w (0.5, 0.25);
  std::printf ("abs %.6f arg %.6f norm %.6f\n", std::abs (z), std::arg (z), std::norm (z));
  show ("sqrt", std::sqrt (z));
  show ("exp", std::exp (w));
  show ("log", std::log (z));
  show ("pow", std::pow (z, w));
  show ("sin", std::sin (w));
  show ("cosh", std::cosh (w));
  show ("tan", std::tan (w));
  show ("asin", std::asin (w));
  show ("atanh", std::atanh (w));
  show ("proj", std::proj (z));
  std::complex<float> f (3, 4);
  std::printf ("float abs %.4f\n", (double) std::abs (f));
  std::complex<float> s = std::sqrt (std::complex<float> (-4, 0));
  std::printf ("float sqrt %.4f %.4f\n", (double) s.real (), (double) s.imag ());
  std::complex<float> e = std::exp (std::complex<float> (0, 1));
  std::printf ("float exp %.4f %.4f\n", (double) e.real (), (double) e.imag ());
  return 0;
}
